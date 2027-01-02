# kijun: brief for Claude

A from-scratch C++ compiler. Its main goal is conformance to the C++ standard.

All design decisions live in `docs/DESIGN.md`, not here. Read it before writing
code, and record new or changed decisions there.

## Source of truth
- The standard is the working draft in `spec/draft/source/*.tex` (LaTeX; fetch it
  with `spec/fetch-draft.sh`, it is not kept in the repository). When a question is about language rules, look it up there;
  don't answer from memory.
- Cite rules by stable section name and paragraph, e.g. `[over.ics.rank]/3`,
  never by section number (numbers change between drafts).

## Working conventions
- Code that implements a rule carries a comment naming the rule, e.g.
  `// [temp.deduct.call]/4`. Tests are tagged the same way.
- Before adding logic, check whether DESIGN.md already assigns that rule to an
  existing mechanism.
- When compilers disagree in differential testing, record whether it is our bug,
  their bug, or a candidate Core issue.
- Every place where the draft is unclear, ambiguous, silent or self-contradictory gets an entry in
  `docs/UNCLEAR.md` (with probes of Clang and GCC in `tests/unclear/`), in the same commit as the [I].

## Dialects
A behavior of Clang, GCC or MSVC that the strict reading of the draft rejects
goes in the catalogue in `formal/Cxx/Dialect.lean` with a probe in
`tests/deviations`. Never accept it silently in the standard dialect.

## Current stage
Build order steps 2 and 3, classes from step 5, and the part of step 1 the subset uses (see
DESIGN.md, build order).
- Reference, phases 1 to 4: `formal/Cxx/PP/`, in four dialects (standard,
  clang, gcc, msvc). `tests/preprocessor/run.sh` checks the standard dialect
  against the draft's examples; `system-headers.sh` compares a compiler's
  dialect with that compiler on every header of its C++ library (`CC=`,
  `STD=`); `tests/deviations/run.py` checks the catalogue.
- Reference, phases 5 and 6: `formal/Cxx/Lex/` (string concatenation, tokens,
  literal types and values). `tests/literals/run.py` checks every case against
  the compilers.
- C++: `src/pp/` covers phases 1 to 4 and `src/lex/` phases 5 and 6, in the
  same dialects. `lex-agreement.sh`, `pp-agreement.sh` and
  `tests/literals/agreement.sh` require them to match the reference;
  `system-headers.sh` also requires that on every library header.
- Reference, phase 7 and execution (step 3): `formal/Cxx/Syntax`, `Sema`,
  `Eval` parse, type-check and run a subset (integers, floating point,
  enumerations, pointers, arrays, references, initializers, functions,
  statements, and classes with data members: aggregates, designated
  initializers, copies, access, layout, pointers to data members; and
  non-static member functions with `this`, default member initializers,
  constructors, destructors and the end of lifetimes, assignment operators with
  their overload resolution, and static members, with constant initialization
  before dynamic initialization of static storage; nested classes, member types
  and type aliases, with qualified names and the access of nested classes;
  bit-fields; and unions with their active member, anonymous unions included;
  variant members of anonymous union members initialized by mem-initializers and named by pointers to
  members, with the variant-member rules of [class.base.init] for unions' own constructors;
  non-virtual inheritance from any number of base classes: base class subobjects in declaration
  order and their Itanium layout (primary base, empty bases at offset 0 unless that conflicts, tail
  padding), aggregates with bases and designators of their members, class member lookup by lookup
  sets merged over the bases ([class.member.lookup]/3 to /6: invalid sets, members found through two
  subobjects of one class) and access through several paths ([class.paths]), base initializers and
  the special members of a derived class, derived-to-base conversions along the unique path to an
  unambiguous base (ambiguous ones ill-formed: conversions, member access by [expr.ref]/9, `.*`,
  `?:`, comparisons, `static_cast` down, and calls that select such a sequence), slicing copies and
  `static_cast` to a derived class, checked by the machine on the recorded path; overloaded functions that
  are not members, with default arguments, implicit conversion sequences and overload
  resolution; overloaded member functions with cv- and ref-qualifiers, static ones among them,
  constructors and assignment operators chosen by overload resolution; `?:` with operands of
  class type ([expr.cond]/4); deleted and non-public destructors, checked wherever one is
  potentially invoked; and virtual functions with those bases: `virtual`, `override`,
  `final` and pure-specifiers, overriding by correspondence and the table of final overriders of each
  class, one entry per base class subobject with the path of `this`, virtual calls by the dynamic type
  recorded in each subobject that has its own virtual table pointer, also during construction and destruction
  ([class.cdtor]/4), virtual destructors, pure virtual functions and abstract classes, and covariant
  return types; and virtual base classes: `virtual` base-specifiers, one subobject per virtual base
  class shared by the subobjects that have it, identified in lookup sets and access by the virtual base
  class and a non-virtual path (`Access.Sub`; dominance [class.member.lookup]/9, [class.paths]/1),
  construction and destruction by the most derived class (mem-initializers of virtual bases ignored
  elsewhere, constructors in complete-object and base-subobject modes recorded in the tree:
  `TFun.vinits`, `TExpr.asBase`, `DtorPlan.vparts`), the potentially constructed subobjects of the
  special members, the Itanium layout of virtual bases (nvsize, primary and indirect primary nearly
  empty bases), and conversions to them by the most derived object's subobject, checked against the
  record of the dynamic type ([conv.ptr]/3, [basic.life]/7, /8, part of [class.cdtor]/3); and virtual
  functions with virtual base classes: a table of final overriders with one entry per function and
  shared subobject, identified by its canonical path in a most derived object (`liftSub`), the final
  overrider of a shared subobject the class's own or the one the direct bases' candidates leave
  ([class.virtual]/2, [I] per subobject, two ill-formed: `groupSubs`, `finalOverriders`,
  `overriderConflicts`), records of the dynamic type that also hold where the recorded class's object
  is, so calls through a shared subobject and from constructors and destructors run in base-subobject
  mode find their entry and adjust `this` through the most derived object, covariant results converted
  by [conv.ptr]/3's conversion (`upcastPtr`), and abstract classes whose virtual base classes are not
  potentially constructed subobjects ([special]/7)); and conversions of pointers to data members
  between base and derived classes: implicit ([conv.mem]/2, ill-formed through an ambiguous,
  inaccessible or transitively virtual base or to an incomplete class), `static_cast` to a base class
  ([expr.static.cast]/11) and the cast notation ignoring access ([expr.cast]/4), their ranking
  ([over.ics.rank]/4.5), the composite pointer type of `==`, `!=` and `?:` ([expr.type]/3), equality
  with its unspecified case ([expr.eq]/5), and their constant evaluation, read per subobject (MODEL 14
  [I]); and construction states of class objects (MODEL 9.1): Ramananandro's chain (`CState`), kept by the
  machine per allocation by canonical path (`Alloc.states`) and set only by steps semantic analysis writes
  (`TExpr.setState` in constructors' lists, `withStates`, `startSteps`; `TFun.finish` after the body;
  `TExpr.target` for a delegating constructor's target; `DtorPlan.members`; `TGlobal.unconstructed`), with
  the checks of [basic.life]/7, [class.base.init]/18, [class.cdtor]/1, /3 and /4's sibling case for every
  class; since S20 also for objects used in their own initializer: what a declaration's constructors
  initialize (the variable, an array's elements, an aggregate's members; `declUnconstructed`, `declSteps`)
  starts unconstructed, for locals, globals and block variables with static storage duration, which are in
  the subset (`TGlobal.block`, `TStmt.staticInit`: initialized the first time control passes through the
  declaration, [stmt.dcl]/3, destroyed in the reverse order of deemed construction, [basic.start.term]/4);
  and `E1.*E2` checked along the path `MemPtr.apply` takes, [class.cdtor]/1, /3 (`checkMemPtrPath`,
  `MemPtr.origin`); a virtual call `f()` from a base class's destructor through a shared record goes to
  that base class's final overrider (`recordSub`, `overriddenEntry`)); and `dynamic_cast` to pointer
  types, with [class.cdtor]/6 checked by the construction states (S22, below); and exceptions (S23,
  below); and named namespaces with qualified names and argument-dependent lookup (S24, below); and
  using-directives, unnamed and inline namespaces and namespace aliases (S25, below); and using-declarations
  at namespace and block scope (S26, below); and member using-declarations of members other than functions
  (S27, below), and of member functions (S28, below); and inheriting constructors (S29, below), and member using-declarations naming assignment operators (S30,
  below); and a class or an enumeration beside other declarations of its name in one scope (S31, below); and
  [namespace.udecl]/8 for member functions after /11's hiding, and default member initializers as
  full-expressions of their own (S32, below); and the implementation's `<typeinfo>` with the origin of tokens,
  and `dynamic_cast` to lvalue reference types (S33, below); and `typeid` with the `type_info` objects, and `==`
  and `!=` on them by [over.match.oper]/3 (S34, below); and using-enum-declarations (S35, below); and anonymous
  unions of namespaces, static ones of blocks and `static` at namespace scope (S36, below); and the names of
  the `type_info` objects of local classes and enumerations and of unnamed member classes (S37, below); and
  classes and enumerations defined in typedef declarations, with typedef names for linkage purposes (S38,
  below); and type aliases of const-qualified types, with the const of class prvalues, and classes and
  enumerations defined after `const` (S39, below); and constexpr and inline variables, with classes and
  enumerations defined after them and in for statements' init-statements and `typedef` after other
  decl-specifiers (S40, below); and constant values of pointers, references and pointers to data members,
  static_assert-declarations, and `static`, `constexpr` and `inline` after a type name (S41, below); and const_cast,
  the casts in C-style and functional notation that cast away constness, and modifications of const objects (S42,
  below); and casts to reference types that bind a temporary, and lifetime extension by every form of
  [class.temporary]/6 (S43, below); and reference members of aggregates bound to temporaries, and the reference
  downcast of a temporary (S44, below); and the owners of those temporaries that by-value parameters and the exception
  object bind, with the policy entry of [expr.call]/7 for parameters with reference members (S45, below); and the
  constant evaluation of conversions between pointers to base and derived classes, with the policy's second choice of
  when a parameter is destroyed (S46, below); and [dcl.ambig.res] by the tracked draft: sizeof's nofun-type-id and the
  trial parse after a declarator's `(` (S47, below); and temporaries of class type created within constant
  expressions (S48, below); and bit-fields in constant evaluation, class prvalue conditionals and commas as constant
  initializers, and pointer members of class temporaries (S49, below); and `dynamic_cast` and polymorphic `typeid` in
  constant evaluation, with `==` and `!=` on `type_info` objects (S50, below); and constexpr functions, member
  functions, constructors and destructors declared and called at run time, with the invocation rules of
  [expr.const.core]/2 decidable without evaluating a body (S51, below); and the constant evaluation of calls of constexpr
  functions over scalars in the machine's constant mode, with the limits of [implimits] as policy entries (S52, below);
  and pointers, references and class objects without constructors in that mode (S53, below); and reference glvalues told
  from indirections, references to temporaries extended by calls, and string literal identities across constant
  evaluations (S54, below); and constexpr constructors and destructors of classes without records of the dynamic type in that
  mode, class results, and constant destruction (S55, below); and objects of polymorphic classes and of classes with virtual
  base classes, member and virtual calls, dynamic_cast and typeid in that mode (S56, below); and unions without an active
  member and active members without scalars in constant objects, and the temporaries of constexpr references destroyed last
  at termination (S57, below); and [basic.start.term]/3 for objects with static storage duration not usable in constant
  expressions (S58, below); and block variables with static storage duration of reference type and those first initialized
  during termination (S59, below); and union members of classes with non-trivial special members by the draft's
  variant-member rules, with union members of polymorphic classes in constant evaluation (S60, below); and explicit destructor
  calls and pseudo-destructor calls, with the lifetimes they end (S61, below); and placement new-expressions with the
  implementation's `<new>`, the reuse of storage and transparently replaceable objects (S62, below); and non-placement
  new-expressions and delete-expressions of single objects with dynamic storage duration (S63, below); and array new-expressions
  and array delete expressions (S64, below); and the nothrow and alignment forms of new-expressions with `std::nothrow`,
  floating-point bounds, `new T[]()`, and no zero-initialization of subobjects user-provided constructors initialize (S65,
  below); and array placement new-expressions in place of an array object of their type (S66, below); and calls of the
  replaceable global allocation and deallocation functions by their operator-function-ids, with storage that holds no object
  (S67, below); and implicit object creation in that storage, chosen at the first operation that depends on it (S68, below); and
  objects of another type and at offsets in an object's storage, created by placement new-expressions in regions of it (S69, below);
  and [basic.lval]/11 for every scalar access, with [expr.add]/6, and implicit object creation by explicit calls of the
  non-allocating forms (S70, below); and implicit object creation's choice beyond the first maximal array (S71, below); and indeterminate and erroneous values of
  unsigned char through [basic.indet]/2's defined uses (S72, below); and the array-to-pointer conversion at the start of storage an
  allocation function call returned, undefined behavior where no set of implicitly created objects can make an operation there
  defined, and another type after a placed class (S73, below); and storage reuse over base class subobjects and bit-fields, placement
  new-expressions into base class subobjects, and the array-to-pointer conversion at a non-allocating call's region (S74, below); and
  dynamic_casts to the operand's own class or a base class checked by [basic.life]/7, /8, and objects in the storage of array
  new-expressions of unsigned char (S75, below); and non-allocating calls at base class subobjects, beside placed objects and over
  bytes with values, without object representations (S76, below); and non-allocating calls at past-the-end pointers, and
  alignment-specifiers of variables, data members and classes, in the layout and the machine's alignment of complete objects (S77,
  below); and new-expressions and delete-expressions of types with new-extended alignment (S78, below); and conditions that declare
  variables and the init-statements of selection statements (S79, below); and the object representations of scalar objects through
  `char` and `unsigned char` and the values of objects created over bytes with values (S80, below); and the bytes of bit-fields and
  padding, with objects of class types created over bytes with values (S81, below); and bit-fields wider than their type (S82, below); and
  the padding of value-initialized objects, every such zero-initialization marked by semantic analysis (S83, below); and the padding of
  objects created over bytes, with S82's after-store stop named (S84, below); and the padding of folded forms, with the bytes of records
  of the dynamic type opaque (S85, below); and special member functions defaulted outside their class, with deleted functions that are
  not members (S86, below); and a union's padding after its active member changes and after its aggregate initialization (S87, below); and a union's padding
  after its copy (S88, below); and [basic.def.odr]/12 by odr-use, with defaulted assignment operators with the `&` ref-qualifier
  (S89, below); and rvalue references, with xvalues and the casts to them (S90, below); and move constructors and move
  assignment operators, with the implicit move constructor (S91, below); and pointers and references to functions, with the
  address of an overload set and of a deleted function (S92, below); and parameters of array and function type, type aliases
  of function types and function type-ids (S93, below).
  `tests/run/run.py` checks each
  program's result against its expectation and against binaries built by the
  compilers.
- Record layout for the subset (Itanium, bit-fields and base classes, virtual ones included) is in
  `formal/Cxx/Sema/Types.lean`, mirrored at the top of `src/lang/sema.cpp`; the
  machine uses it for the cells of subobjects, for pointer comparison, and for the
  width and memory location of bit-fields.
- Floating point is computed in software by `formal/Cxx/Sema/FloatArith.lean`
  and its mirror `src/lang/floatarith.cpp`; `tests/floats/run.py` compares both
  with each other and with the host's IEEE arithmetic, operation by operation.
- C++, phase 7 and execution: `src/lang/` mirrors that subset (parser, semantic
  analysis, abstract machine); `tests/run/agreement.sh` requires the same
  outcome as the reference on every program.
- Class prvalues initialize their result object in place; initialization lists
  address subobjects by path in both implementations.
- The parser keeps no table of names. Semantic analysis's declarations and name
  lookup are `formal/Cxx/Sema/Lookup.lean`, mirrored by `src/lang/lookup.h`: the
  parser appends each declaration to an event log at its point of declaration
  (scopes, declarations, members, classes, the start and the completion of a
  definition), and a lookup point is the log up to it with the scope chain and the
  access context there; a scope that ends keeps its declarations in the log and
  leaves the chain (MODEL 2.1, 14).
- The event log's types come from one schema, `schema/events.schema`, by the
  generator `build/schemagen` (`src/schema/gen.cpp`; `make generate`): typed IDs, in a
  module of their own below the syntax tree (`formal/Cxx/Ids.lean`, `src/lang/ids.h`), the
  events, the keys of entities and their equality-keyed tables (`table`, instances of
  `formal/Cxx/Table.lean`), the reads and their invalidation rule `matches`, and a printer,
  written to `formal/Cxx/Sema/Events.lean` and `src/lang/events.h`; all four files are checked
  in and checked current by `make test`. Hand-written types the schema names are in
  `EventTypes.lean` and `eventtypes.h`. DESIGN.md "Storage" lists what the generator
  must take over next.
- Queries are written in `formal/Cxx/Query.lean` (a tree of reads, so each records
  what it read); `classify` is the first. `Formal/Lookup.lean` proves that it gives
  the same answer after events that answer none of its reads (MODEL 5, tracked
  reuse). The C++ parser checks every reuse that rule allows with `--check-reuse`,
  and both tools print the log (`events` mode); `tests/run/events.sh` requires the
  same log from both on every program and no reuse mismatch. Nothing reuses answers
  yet.
- Access through base classes ([class.access.base], [class.protected]) is one
  module, `formal/Cxx/Sema/Access.lean`, mirrored by `src/lang/access.h`.
- Phase 7 runs one top-level declaration at a time (`formal/Cxx/Translate.lean`,
  `lang::translate`), and the parser asks every question about a name through one
  query, `classify(context, name)`, answered by that lookup at the lookup point.
  Complete-class contexts are parsed at the end of the outermost class, where a
  search in a class scope reads the class's members in the log, all of them by then
  (MODEL 14). Semantic analysis keeps no scopes of its own: the tree records with each
  unqualified-id the lookup set `classify` found (`Ref`, event IDs) and with each declaration
  its event and the innermost lookup's answer before it (`prior`); semantic analysis keeps
  its entities by event ID (`Env.decls`, C++ `entityOf`) and binds names to them.
  Completeness is answered from the log's `complete`/`enumComplete` events at the point
  analysis has reached (`Lookup.isComplete`, `Env.point`). `Formal/Binding.lean` proves the
  binding and completeness properties. Member access `E.m`, `E->m`, `E.C::m`, `C::m`, `&C::m`
  and designators are the same query, asked by semantic analysis at its point
  (`Lookup.classifyAt`, `.own`/`.member`, reads recorded; `Env.lookupMember`) and bound to the
  entity of its lookup set. A data member's entity (type, qualification, width, access, index among
  the subobjects) is bound at its point of declaration, analysis's point moving past it, and checked
  at the closing brace against the complete class (`classEntities`, `Env.boundAre`), so `E.m`, `E->m`
  and `&C::m` in the class's own definition run ([expr.ref]/5; Clang rejects `E.m` there, catalogue
  `member-access-in-class-definition`), and a search there that differs from the complete class's is
  diagnosed ([class.member.lookup]/6, MODEL 14 [I]); mem-initializer-ids are bound by the parser's `Ref`; the access rules'
  view of base classes comes from the log's `define` events (`Lookup.viewAt`); what still goes by
  name is in MODEL 14, [I]. Each parameter-declaration-clause has one function parameter
  scope, entered again for the body.
- A construct outside the subset stops as `not in the reference yet`, never as
  `ill-formed` (`isNotYet`); `tests/run` expects that outcome of well-formed
  programs (`later-*.cpp`).
- Implicit conversion sequences and their ranking ([over.ics.rank]), [over.match.best] and the
  tournament are one pure module, `formal/Cxx/Sema/Overload.lean`, mirrored by
  `src/lang/overload.h`; semantic analysis forms the sequences (`stdSteps`, `icsValue`,
  `icsRef`, `icsList`, `icsObject`) and selects with `choose`. Calls of functions and of member
  functions, constructors and assignment operators all use it; there is no other ranking
  (MODEL 14).
- The policy object (DESIGN.md, component 1) is `formal/Cxx/Policy.lean`, mirrored by
  `src/policy.h`. Its first entry is the order of the evaluations the draft leaves open
  (unsequenced operands, [intro.execution]/10; parameter initializations, [expr.call]/8):
  left to right or right to left, `--order ltr|rtl` of both tools. Semantic analysis applies it in
  one sequencing step (`formal/Cxx/Sema/Sequencing.lean`, `Sema::sequence`) that writes a `Seq`
  into every node whose order is open; orders fixed by a rule are the node's own. The machine
  only follows the recorded order. `tests/run/run.py` and `agreement.sh` run every program under
  both orders; a program whose behaviour differs declares the second with `// expect rtl:`.
  The policy also says when a parameter is destroyed ([expr.call]/7), recorded per parameter, and
  whether an implicit assignment assigns a shared virtual base class subobject once per direct base
  class (`each`, as Clang and GCC) or once (`--vbase-assign each|once`, [class.copy.assign]/12),
  decided where the implicit assignment operators are defined; and how far the stack is unwound before
  `std::terminate` (`--terminate-unwind itanium|full`, [except.handle]/7, /8), recorded by the
  sequencing step (S23).
- Semantic analysis, not the machine, decides temporaries (discarded-value expressions are
  materialized, [expr.context]/2), each class's plan of destruction (`DtorPlan`,
  [class.dtor]/13) and `main`'s final `return 0`. What the machine still decides is listed in
  MODEL.md 14 (block-exit and full-expression cleanups, union member lifetimes on
  initialization and the construction states they end, string literal sharing; since S49 the bit-field store value,
  `bitValue`, is shared with constant evaluation).
- Functions, classes, enumerations and variables are entities with IDs (MODEL 3; S8, S10, S11). Classes and
  enumerations are entries of equality-keyed tables of the schema (`ClassKey` with `ClassId`,
  `EnumKey` with `EnumId`): the parser decides each ID from its key (name and target scope, or for an
  unnamed one the event of its first declaration) before anything stores it, keeps the tables with the
  log (`Lookup.State.classes`, `.enums`), checks that the key gives the class its lookup found
  (`keyedClass`), and rejects a class and an enumeration with one key ([basic.link]/11); types,
  events, layouts, the typed tree and the machine carry the typed IDs, and nothing is identified by a
  token position. The table of functions, keyed by the schema's
  `Fun` node with `FunId` (`schema/events.schema`), is `formal/Cxx/Sema/Entities.lean`, mirrored by
  `src/lang/entities.h`. Semantic analysis decides each declaration's function from its key
  (`Fun.same`: the declarations correspond, [basic.scope.scope]/4, in one scope, [basic.link]/8, or
  share a name with C language linkage, [dcl.link]/7), the implicitly declared special members
  included; calls, constructors' initializations and plans of destruction carry the ID, and the
  machine runs that function's definition (`Program.def?`), never finding one by name.
  Variables are entries of the schema's table `Vars`, keyed by `VarKey` with `VarId`: semantic analysis
  decides each ID from its key before it stores it (`declare`, `Env.declareVar`; C++ `declareVar`):
  `named(scope, name)` at namespace scope, `member(cls, name)` for a static data member, whose
  definition outside the class gets its declaration's ID only if that key is in the table
  ([dcl.meaning.general]/3), `local(event)` for one without linkage, `param(fn, k)` for a parameter no
  event declares (unnamed, or of an implicitly defined copy function), `anon(cls)` for an anonymous
  union variable. The typed tree names objects by `Obj` (a `VarId`, or a `TempId` for a temporary a
  reference extends, from a counter of its own, `Env.nextTemp`); the machine gives each its
  allocation, per program or per execution of its declaration in each call; nothing orders the IDs.
  `Formal/Entities.lean` proves redeclarations get one ID and the table's invariants, and the
  properties of every equality-keyed table once, with their corollaries for `Vars`; both tools print
  the tables of classes, enumerations, functions and variables after the log (`events` mode).
- A pointer to data member's value (`MemPtrV` in `formal/Cxx/Sema/MemPtr.lean`, mirrored by
  `src/lang/memptr.h`; `TExpr.memPtr`, `Val.memPtr`; C++ `TK::MemPtr`, `VK::MemPtr`) is the class of
  its member, the path of the subobject it selects there (`[k]`, or `[k, j]` for a member of an
  anonymous union member) and at most one of two paths of base-specifiers relating that class to the
  class of its type: `down` after implicit conversions ([conv.mem]/2, `.memPtrConv`), `up` after
  `static_cast` to a base class ([expr.static.cast]/11, `.memPtrCast`); none for the null value. The
  machine and constant evaluation apply that module's `toDerived`, `toBase`, `apply` and `memPtrEq`
  (MODEL 9.1, 14: undefined where the paths do not cancel, read per subobject); semantic analysis
  records how [expr.eq]/5 compares two values (`.memPtrCmp`, the parts and the paths' first steps: none
  for a union, one otherwise; unspecified for members of two unrelated classes; `Formal/MemPtr.lean`).
- Virtual functions (S14, S15): semantic analysis decides at a class's closing brace what each member
  function overrides ([class.virtual]/2, `Fun.same`'s correspondence with the class ignored, MODEL 14
  [I]) and the class's table of final overriders (`ClassInfo.virtuals`, `overriderTable`), one entry per
  virtual function of each base class subobject, by its path, with the path of the final overrider's
  `this`, which goes into the program by `FunId` (`Program.vtables`); a call is virtual unless qualified
  (`VCall` on `.mcall`). The machine knows the dynamic type from a record in the first cell of each
  subobject whose class is dynamic without a primary base (`ClassLayout.vptr`, where the Itanium
  virtual table pointers are, `Val.dyn`: the class and the path from its object to the record), set only
  by the steps semantic analysis puts in constructors (`withDynamic`, `setDynamic` with the records'
  paths, `Layouts.owners`) and plans of destruction (`DtorPlan.dynamic`); a virtual call reads the
  record of the subobject called on, finds that subobject's entry and runs its final overrider,
  detecting [basic.life]/7, [class.base.init]/18 (for polymorphic classes), [class.cdtor]/4 and
  [class.abstract]/6. `Formal/Virtual.lean` proves the table's and the steps' cheap properties.
- Construction states (S19, MODEL 9.1 and 14): a subobject without an entry inherits its enclosing
  object's (`inheritState`); objects no constructor initializes are not tracked ([I]: an aggregate may be
  used during its aggregate initialization; a static object with a dynamic initializer that is not a
  constructor's is within its lifetime from the start). The object under construction or destruction of
  [class.cdtor]/4 is the innermost in the lattice of the object expression's object (`innermost`); /18 is
  checked on that object before its conversions (`peelBases`). The records' checks run first and keep
  their messages. `Formal/Construction.lean` proves the steps' order and that they are only inserted.
- Virtual functions with virtual base classes (S17): the table of final overriders (`overriderTable` in
  `formal/Cxx/Sema/Elab.lean`, `buildTable` in `src/lang/sema.cpp`) and the record of the dynamic type
  (`Val.dyn`, C++ `VK::Dyn` with `dynPaths`) are described in MODEL 14, "Virtual functions";
  `Formal/Virtual.lean` proves that without virtual bases the table is S15's.
- Member function calls in the class's own definition (S21): each member function has its record
  (`Env.recs`, C++ `recs`: name, types, qualifiers, `static`, access, `deleted`, `virt`, its `FunId`)
  at its point of declaration, reached by its place among the members (`MethodDef.place`,
  `Env.declareMethod`), and checked at the closing brace against the complete class
  (`Env.recordsAre`); `C::f()`, `f()`, `E.f()` and `E->f()` there take their candidates from those
  records (`Env.candidates`), with the contrived object of [over.call.func]/3 where there is no `this`
  and [class.member.lookup]/6 compared for `C::f()` and `E.f()`. The table of functions is in the
  order of the member-specification (MODEL 3 [D]). A derived-to-base conversion needs the derived
  class complete in both implementations ([conv.ptr]/3, [dcl.init.ref]/4). Assignments to an object of
  a class in its definition and default arguments of member functions stop as not in the reference yet.
- `dynamic_cast` to pointer types (S22): parsed as `CastKind.dynamic` (C++ `EKind::DynamicCast`) and
  analyzed by `dynCast` (Elab.lean, `Sema::dynCast`): [expr.dynamic.cast]/1, /2, /5 with the rules in
  the messages, /3 and /4 the implicit conversion `convertStd` (access as for it), otherwise
  `TExpr.dynCast` (C++ `TK::DynCast`) with the operand's class and the target class or void. The run-time
  check of /9 is one pure module, `formal/Cxx/Sema/DynCast.lean`, mirrored by `src/lang/dyncast.h`, of the
  table of each polymorphic class's base class subobjects in the program (`Program.dynClasses`: identity,
  canonical path, class, public by the most accessible path, `View.subAccess`; MODEL 14 [I]) and of what
  the record of the dynamic type gives (`dynCastPtr`, `recordSub`); the machine checks /7 ([basic.life]/7)
  and, by the construction states, [class.cdtor]/6 and [class.base.init]/18 for the innermost object under
  construction or destruction, which the record holds as the most derived object (MODEL 9.1).
  `Formal/DynCast.lean` proves the cheap properties. `dynamic_cast` to reference types, `typeid`,
  `reinterpret_cast` and `const_cast` stop as not in the reference yet.
- Exceptions (S23, MODEL 9.1 and 14): try-blocks with handler-seqs (each handler one block scope with its
  compound-statement, both control-flow-limited, [except.pre]/3) and throw-expressions as
  assignment-expressions (`?:` operands, [expr.cond]/2 narrowed; `,`) in both parsers; semantic analysis
  checks [except.throw]/3, /5 (today's `copyFrom` and `dtorCheck` in a context unrelated to the class),
  [except.handle]/1, /2, /5, gives each handler a variable entity (`local(event)`, or the new key
  `handler(scope)` of an unnamed one) and its initialization from the exception object (`TExpr.caught`,
  `.caughtValue`; `THandler`), and records `TExpr.throwE` with the exception object's type and
  copy-initialization. The match ([except.handle]/3) is one pure module, `formal/Cxx/Sema/Except.lean`
  (namespace `Catch`), mirrored by `src/lang/except.h`, reading `Program.excClasses` (each class thrown, its
  unambiguous public base classes by S22's `View.subAccess`, with paths). Destructors have non-throwing
  exception specifications and every other function potentially-throwing (`Lookup.Fun.nonThrowing`,
  recorded as `TFun.nothrow`). The machine's exceptions are a result of `M` of their own (`Stop.thrown`,
  C++ `Machine::Exc`): the search runs at the throw over a stack of guards (try blocks, non-throwing
  bodies, non-block variables' initializations, handlers' variables' initializations, [except.throw]/9),
  the cleanup points (full-expressions, blocks, calls' parameters, handlers) destroy on its way through the
  construction states, a stack of active handlers gives `throw;` its exception, the exception object is
  destroyed at its last point of potential destruction, and `std::terminate` is an outcome
  (`terminate: <situation>`; `run.py`'s `terminate` expectation wants SIGABRT from the binaries). The policy
  entry `terminateUnwind` (`--terminate-unwind itanium|full`) says how far the stack is unwound before
  `std::terminate` ([except.handle]/7, /8), recorded by the sequencing step; its default is what Clang and
  GCC do. [stmt.dcl]/3's retry is modelled. [except.ctor]/3: semantic analysis records in each list of
  initializations which subobjects are known to be initialized (`TExpr.done`, C++ `TK::Done`, after each
  base, member, virtual base or element: `Env.doneAt`, `memberDone`), and the machine destroys those whose
  initialization completed when an exception ends the initialization (`initKnown`, `State.known`);
  [except.ctor]/4 (delegating constructors) too. `Formal/Except.lean` proves the cheap
  properties. Function-try-blocks, noexcept-specifiers and the noexcept operator stop as not in the
  reference yet, each saying which. Catalogue: `throw-copy-initialization`, `catch-pointer-reference`,
  `aggregate-member-destructor-unwind` (GCC).
- Namespaces (S24, MODEL 2.1, 2.3, 3 and 14): named and nested namespace-definitions at namespace scope,
  in both parsers (`namespaceDef`, `topLevel` with a stack of `Brace`s); a namespace is an entity of the
  schema's table `Namespaces`, keyed by `NsKey` `named(scope, name)` with `NsId`, decided by the parser
  (`State.introduceNamespace`): its first definition binds the name (`decl` of kind `namespace(ns, scope)`)
  and opens its scope (region `namespace(ns)`), and each later definition enters that scope again without an
  event, as a function body its parameter scope, so every key that names a target scope by its `ScopeId`
  gives one entity across the parts; `Fun.free` has the namespace (`ns:NsId?~`, printed only when present,
  the generator's new `?~`), and [dcl.link]/7 across namespaces. `classify` has the lookups `nested` (a
  name before `::`), `inNs(s, nested)` (qualified lookup in a namespace, [namespace.qual]/1) and `fnsIn(s)`
  (argument-dependent lookup's search), each reading one `names` read; `nestedName` gives a namespace or a
  type (`Nested`), with `::` for the global namespace; after a qualified declarator-id or class-head-name
  the chain has that namespace's scopes (`State.inNamespace`, `State.inClass`), and [expr.prim.id.qual]/3's
  enclosure is checked (`State.encloses`). Definitions by qualified names (`R N::f() {}`) redeclare a
  nominable function of the namespace ([dcl.meaning.general]/3, [basic.scope.scope]/7). Function
  declarations at block scope (`Stmt.funDecl`). Argument-dependent lookup ([basic.lookup.argdep]) is a pure
  module, `formal/Cxx/Sema/Adl.lean`, mirrored by `src/lang/adl.h`, of the argument types and the tables
  (`Env.adlTables`, `ClassInfo.nsScope`, `Env.classNs`), searching each associated namespace from the call's
  point (`Ref.point`), suppressed by `Ref.qualified`, `Ref.paren`, a class member, a block-scope function or a
  non-function; its functions join the candidates (`callCandidates`). `Formal/Entities.lean`,
  `Formal/Lookup.lean`, `Formal/Binding.lean` and `Formal/Adl.lean` prove the cheap properties.
  Catalogue: `qualified-definition-block-declaration`, `c-linkage-global-variable` (GCC).
- Using-directives, unnamed and inline namespaces, namespace aliases (S25, MODEL 2.1, 2.3, 3, 5 and 14): a
  using-directive is an event, `usingDirective(scope, ns, nsScope, encl, isInline)`, with the scopes of
  the namespaces enclosing the nominated one, and the read `directives(scope)` answers it; the
  definitions of an unnamed namespace (key `NsKey.unnamed(scope)`, one ID per scope,
  `State.introduceUnnamed`) and of an inline namespace (`introduceNamespace` with `isInline`) commit the
  directive the draft inserts ([namespace.unnamed]/1, [namespace.def.general]/6), which records that the
  namespace is inline (/4, `State.isInlineNs`); an alias is a `decl` of kind `namespaceAlias(ns, scope)`,
  no entity. Unqualified lookup is `unqualQ`: [basic.lookup.unqual]/1, /2 (`activeFrom`, `activeIn`: the
  directives active in the scopes passed, transitively; each nominated namespace searched with the scope
  of the chain that contains it), the searches united by `unite` (no discarding across searches;
  [basic.lookup.general]/1: two types or namespaces that are not one, or a type or namespace with
  anything else, are `Found.nsAmbiguous`; declarations of other kinds go to semantic analysis together,
  which calls them ambiguous unless they are functions or one declaration, `Env.ambiguousRef`).
  Qualified lookup in a namespace is `qualNs` ([namespace.qual]/1: the namespace and its inline namespace
  set, `inlineSet`, then the namespaces nominated there, each a root once and each scope searched once,
  `searchAll`); the lookups `nsName`, `inNs(s, w)` with `Want.ns` ([basic.lookup.udir]/1) and
  `nominable(s)` ([basic.scope.scope]/7: for qualified declarator-ids and class-head-names, whose target
  scope is that of the declaration found, and for [namespace.def.general]/2). Both parsers parse unnamed
  and inline definitions, `A::inline B`, aliases and using-directives at namespace and block scope
  (`Parse.namespaceDef`, `nsSpecifier`, `namespaceAlias`, `usingDirective`); a using-directive or alias in
  a class is ill-formed. Argument-dependent lookup's associated namespaces are the innermost enclosing
  non-inline namespaces and their inline namespace sets (`Adl.nonInline`, `Adl.inlineSet`). A function of
  an unnamed namespace has internal linkage and so no C language linkage ([basic.link]/4, [dcl.link]/5;
  `Env.internalNs`), and `main` with C language linkage is ill-formed ([basic.start.main]/3).
  `Formal/Lookup.lean` proves that without directives the lookups are S24's and that `qualNs` ends on a
  cycle and searches each scope once; `Formal/Binding.lean`, `Formal/Entities.lean` and `Formal/Adl.lean`
  the binding, table and ADL properties. Using-declarations, attributes on namespaces and on
  using-directives, splice-specifiers and a namespace-definition of `std` stop as not in the reference
  yet, each saying which; so does an anonymous union of a namespace with internal linkage. Catalogue:
  `namespace-alias-own-name` (Clang), `using-directive-undeclared-std`, `namespace-alias-undeclared-std`
  (GCC), `namespace-definition-ambiguous-inline` (Clang), `qualified-definition-two-target-scopes`
  (Clang), `c-linkage-internal`, `c-linkage-main`.
- Using-declarations at namespace and block scope (S26, MODEL 2.1, 2.3, 3, 5 and 14): a using-declarator is
  an event of its own, `usingDecl(scope, name, kind, target)`, one for each declaration it names, committed
  at its locus ([basic.scope.pdecl]/4) by both parsers (`Parse.usingDeclaration`, `State.declareUsing`), the
  set fixed there ([namespace.udecl]/9); the read `names(scope, name)` answers it too, so no new read. A
  single search replaces it by its targets ([basic.lookup.general]/3: `declsOf`, `declOf`), each declaration
  once, and discards classes and enumerations if other declarations are found (/4, now as written), so
  `unqualQ`, `qualNs` ([namespace.qual]/2's `BD::a`) and argument-dependent lookup's `fnsIn` see it; the
  `innermost` and `nominable` lookups leave using-declarators out ([basic.scope.scope]/4, /7), `innermost`
  reporting the declarations they name (`Found.via`, `Ref.via`). The lookup for a using-declarator is
  qualified lookup in a namespace, `::`, a class (only an enumerator, /7, accessible, /14) or an enumeration
  (the lookup `inScope(s)`, `enumScopeOf`); it keeps the classes /4 would discard (`Found.named`, /1); a
  namespace (/6), a template-id (/5) or nothing found is ill-formed. [namespace.udecl]/10's conflicts are
  checked in both orders and for both sentences: by kinds in the parser (`kindsConflict`, `notUsing`), for
  variables, functions and enumerators in semantic analysis (`Env.denot`, `Denot.conflicts`,
  `Env.usingDecl`, `Env.usingConflicts`); [I] "target scope of B" read as its host scope (the example's
  `void h(); using A::h;`), and a using-declarator in a function body does not conflict with a parameter
  (catalogue `using-declarator-parameter-name`, Clang). A using-declaration introduces no entity: names are
  bound to the named declarations' entities; enumerators named through their enumeration are bound by their
  events in the enumeration's scope after its closing brace; `Env.ambiguousRef` accepts one entity found
  twice (`Env.oneEntity`). `Formal/Lookup.lean` (`names_matches`, `declOf_none`, `declsOf_not_using`),
  `Formal/Entities.lean` (`declareUsing_tables`, `usingDecl_env`), `Formal/Binding.lean`
  (`declOf_decls_origin`, `declOf_using_found`) and `Formal/Adl.lean` prove the cheap properties. Member
  using-declarations, inheriting constructors, `using enum`, `typename` and `...` in a using-declarator stop
  as not in the reference yet, each saying which. Catalogue: `using-declaration-later-default-argument`,
  `using-declarator-parameter-name` (Clang).
- Member using-declarations of members other than functions (S27, MODEL 2.1, 2.3, 3, 11 and 14): a
  using-declarator that is a member-declaration is an event of its own, `memberUsing(cls, access, name,
  kind, target)`, one for each declaration it names, committed at its locus by both parsers
  (`Parse.memberUsingDeclaration`, `State.declareMemberUsing`; `ClassDef.usings`), keyed by the class as
  members are; the read `member(cls, name)` answers it too. The class search replaces it by its target
  (`membersOf`, `Member.viaUsing`), so the declaration set of `S(N, C)` holds the named base members with `C`
  as the subobject ([class.member.lookup]/2, /3) and /5's merge compares the sets after the replacement
  (`Found.sameDecls`; C++ `sameDeclsOf`); `Found.homes` (`Home`) records where a set was found, with the
  using-declarators' accesses, so access control is applied to the using-declarator
  ([class.access.general]/4; `MemberFound.homes`, `Env.memberOkIn`, `Ref.homes`, C++ `homeOpts`); a member
  found through one is its own entity with its own class (`MemberFound.decl` is the entity's `owner`), reached
  by the unique path to it ([expr.ref]/9, [namespace.udecl]/15), `&D::m` of type `int B::*`. Checked: /3 (a
  base class, or enumerators only), /4 (a destructor), /5, /6, /8 (by the declarations named, both forms),
  /10 in the class in both orders (the parser by kinds, `notUsing`, semantic analysis by `Denot.conflicts` at
  the closing brace), /14. The `innermost` lookup leaves a class's using-declarators out and reports their
  targets in `via`. `Formal/MemberLookup.lean` (`membersOf_none`, `homeOf_none`, `readOwnSet_none`,
  `membersOf_using`, `membersOf_using_only`), `Formal/Binding.lean` (`lookupMember_bound` with the owner) and
  `Formal/Entities.lean` (`declareMemberUsing_tables`) prove the cheap properties. Operator and conversion
  function names, injected-class-names, a type beside a member of its name that is not one, inheriting
  constructors, `using enum`, `typename` and `...` stop as not in the reference yet, each saying which.
  Catalogue: `using-declarator-member-conflict`, `using-declarator-member-duplicate` (Clang),
  `using-declarator-member-typedef`, `address-of-member-two-subobjects` (Clang and GCC), and
  `designator-base-member` (probe 3).
- Member using-declarations naming member functions (S28, MODEL 3, 7, 11 and 14): no new event or read. The
  parser has no function signatures, so [namespace.udecl]/11's hiding (base member functions that, considered
  as members of the using-declarator's class `x`, correspond to a function of `x`, [basic.scope.scope]/3, /4)
  is semantic analysis's, applied to each lookup set a search answers (`Env.hide`, `Env.hideFound` in
  `Env.lookupMember`, `correspondsIn` on the records `Env.methodOf` gives; C++ `hidden`): from a complete
  class's all its declarations, in a class being defined those before the point, and a search differing from
  the complete class's is [class.member.lookup]/6's (MODEL 11 [I]). The candidates of a member call
  (`Env.candidates`, `Env.ofClass`, `mkCand`, `Cand`; C++ `candidates`, `Cand`) are the set's member functions
  of every class that declares one, each its class's record, with the class of its implicit object parameter
  (`Cand.obj`: the using-declarator's class for a non-static function it names, /12 with
  [over.match.funcs.general]/4) and of which it is a direct member (`Cand.cls`, where `this` is converted,
  [expr.ref]/9; ambiguous: [namespace.udecl]/15's message), whether a using-declarator named it, and its homes
  for access, applied to the using-declarator and only to the selected function ([class.access.general]/4);
  no new `FunId`. /14 moved after the hiding: the parser records the declarations not accessible at the
  using-declarator (`MemberUsing.inaccessible`, `inaccessibleQ`; C++ `Lookup::inaccessible`), semantic analysis
  reports one the using-declarator names, at the class. /10 in a class: member functions it names conflict
  with no member function (`Denot.mfn`). Virtual functions: overriding and `overriderTable` unchanged, an
  unqualified call through a using-declarator virtual, a qualified one not ([class.virtual]/2, /16). Bug found
  and fixed: analysis's point never moved past a member using-declarator's events (`Env.pastUsings`, C++
  `pastUsing`, at its place among the members). The C++ messages of member calls and of
  [class.member.lookup]/6 are now the reference's. `Formal/MemberLookup.lean` (`hide_sub`, `hide_removed`,
  `hide_none`), `Formal/Binding.lean` (`hideFound_*`, `lookupMember_bound`, `candidates_in_set`),
  `Formal/Entities.lean` (`pastUsings_point`) and `Formal/Virtual.lean` (`baseVirtualsAt_later`,
  `declareMethod_later`: a record does not depend on how far the point has moved, so the table of final
  overriders is that of the class without its using-declarators) prove the cheap properties. `&D::f` stops
  with the other pointers to member functions. /8 was still the parser's, before the hiding, until S32 (MODEL 11).
  Catalogue: `using-declarator-hidden-inaccessible` (Clang and GCC), `using-declarator-hidden-inaccessible-earlier`
  (Clang), `using-declarator-hidden-ref-qualifier` (GCC).
- Inheriting constructors (S29, MODEL 2.1, 3, 7, 9.1, 11 and 14): a using-declarator names a constructor when
  the search in the class `C` its nested-name-specifier names finds `C`'s injected-class-name ([class.qual]/1;
  the lookup `.own C`, `namesCtor` in both parsers, replacing S26's textual `inheritsCtor`), so `using T::B;`
  through an alias does and `using T::T;` finds nothing (catalogue `using-declarator-constructor-terminal-name`,
  Clang and GCC); at namespace or block scope it is ill-formed by [namespace.udecl]/7, in a class it names a
  direct base class (/3) once (/8), with no access check (/14), and it is no event: it binds no name (/2), so the
  log of every program is unchanged (`ClassDef.inherits`, C++ `ast.inherits`). At the closing brace semantic
  analysis computes the constructors the class inherits (`inheritCtors`, `inheritedRaw`, `inheritedOf`; C++
  `inheritCtors`): each nominated base class's, its inherited ones included (chains), less those with the
  parameters of one of the class's own, the implicitly declared ones included (/11), each once by its `FunId`
  with its ways and base class subobjects (`CtorInfo.inh`, `Inherited`), appended to `ClassInfo.ctors`; no new
  `FunId`. They are candidates of every initialization by a constructor (/13: `ctorCands`, `chooseCtor`,
  `userByCtor`, `copyFrom`, `defaultCtor`), `explicit` and deletedness kept, but not for one argument when
  [over.match.funcs.general]/9 excludes them (`exclSingle`, [I] `C` the class whose constructor it is); the
  tie-breaker of [over.match.best.general]/2 between constructors of a class and of its base class is
  `Overload.betterCtor` (`CtorOrigin`, `chooseCtorOf`), reachable between two inherited ones; access is /16's,
  [I] as for the base class subobject of the object initialized (`Env.ctorAccessOk`); a class with them is not
  an aggregate ([dcl.init.aggr]/1), and one without a default constructor of its own has an inherited one as its
  default constructor. An initialization by one is `TExpr.inherit` (C++ `TK::Inherit`) with the class's plan,
  decided at the closing brace and again after its default member initializers (`Inherited.plan`,
  `inheritInits`): the lists of a most derived object and of a base class subobject, as defaulted default
  constructors would initialize the class and each base class subobject on a way, the constructor's subobject
  `TExpr.inherited`, with their construction states, records of the dynamic type and `TExpr.done` steps, the
  parts not making them deleted ([class.default.ctor]/2: `ClassInfo.defaultBlocked`); /2 (two base class
  subobjects of the constructor's class) is ill-formed when selected. The machine initializes the parameters
  first, once, then runs the list, the constructor on those parameters (`inheritInto`, `inheritedInto`, `call`'s
  `keep`); as a base class subobject whose constructor's subobject is a virtual base class's, the arguments are
  not evaluated (`omits`; catalogue `inherited-constructor-omitted-arguments`, Clang). `Formal/Overload.lean`
  (`betterCtor_asymm`, `selectCtor_correct`, `betterCtor_none`), `Formal/Entities.lean` (`inheritCtors_tables`,
  `inheritCtors_none`, `inheritedOf_from_base`), `Formal/Binding.lean` (`ctorCands_sublist`,
  `ctorCands_no_inherited`, `chooseCtorOf_none`) and `Formal/Construction.lean` (`inheritInits_last`,
  `inheritExpr_plan`, `inheritInto_params_first`, `inherit_omitted`) prove the cheap properties. Catalogue:
  `using-declarator-constructor-terminal-name` (Clang and GCC), `inherited-constructor-tie-break-types`,
  `inherited-constructor-omitted-arguments` (Clang). Default arguments of constructors, the ellipsis, rvalue
  references and templates stay outside the subset.
- Member using-declarations naming assignment operators (S30, MODEL.md 2.1, 3, 7, 11 and 14): `using B::operator=;`
  (an operator-function-id, [namespace.udecl]/1) is no event: the search for `operator=` in `B` finds `B`'s
  implicitly declared copy and move assignment operators, which have no events, and nothing in the subset searches
  `operator=` in the log, so the parser records it on the class (`ClassDef.assignUsings`, `AssignUsing`; C++
  `ast.assignUsings`) after /3 (a base class), and at namespace or block scope it is ill-formed by /7, through a
  namespace or an enumeration by the empty search ([over.assign]/1: `usingAssignNotMember`); every log is
  unchanged. At the closing brace semantic analysis takes each named set from the complete base class
  (`ClassInfo.assignSet`: its `assigns`, then its own `usingAssigns`, so chains work), less those that, considered
  as members of the class, correspond to one of its own assignment operators, the implicitly declared ones
  included (/11; `AssignInfo.keyIn` with `Fun.same`; C++ `assignCorresponds`), checks /14 (accessible as a member
  of the base class, from the class) and /8 (literally, after the hiding) there (`namedAssigns`,
  `checkAssignUsings`), and keeps them apart as `ClassInfo.usingAssigns` (`AssignCand`: the operator's record and
  `FunId`, its class, the using-declarator's access, `via`); `ClassInfo.assigns`, and so [class.copy.assign]/2, /4,
  /7's deletedness, /9 and the memberwise definitions, is unchanged; no new `FunId`. `selectAssign`'s candidates
  are the search's ([over.match.oper]/3: `assignCands`; C++ `assignSetN`, `assignAt`), /9 of
  [over.match.funcs.general] excluding a deleted defaulted move one of the base too, the implicit object
  parameter the class's (/12), access through the using-declarator for the selected one only, the object
  converted to the operator's class (/15's message if ambiguous), a trivial base operator copying the cells of
  that subobject; [class.copy.assign]/7's overload resolution for members and bases is the same `selectAssign`.
  [I] A defaulted operator is performed as a copy of the cells only when each subobject's selected operator is a
  direct member of its class (/9 asks it of base classes, MODEL 14). [I] [class.copy.assign]/8's "always hidden"
  read as name hiding by the class search, not [basic.scope.scope]/4's correspondence (MODEL 11, candidate Core
  issue). `Formal/Binding.lean` (`assignCands_none`, `assignCands_in_set`, `namedAssigns_from_base`,
  `checkAssignUsings_ok`, `namedCands_mem`, `checkAssignUsings_none`) and `Formal/Entities.lean`
  (`usingAssigns_from_base`, `assignSet_own`) prove the cheap properties. `operator=` named explicitly, other
  operator functions and conversion functions in a using-declarator, and a virtual assignment operator stop as not
  in the reference yet. Catalogue: `using-declarator-function-duplicate`, `trivial-assignment-base-using-declarator`,
  `trivial-assignment-member-using-declarator` (Clang and GCC), probes added to `using-declarator-hidden-inaccessible`
  and `using-declarator-hidden-ref-qualifier`.
- A class or an enumeration and other declarations of its name in one scope (S31, MODEL.md 2.3, 11 and 14): a
  class or an enumeration does not correspond to a variable, a non-static data member other than of an anonymous
  union, an enumerator or a function of its name ([basic.scope.scope]/4), so both tools accept them in either
  order in namespace, block and class scopes. [basic.lookup.general]/4 is applied by every single search, the
  class search included ([class.member.lookup]/3): after the replacement of member using-declarators and a
  type-only restriction, classes and enumerations are discarded if any other declaration is found
  (`keptMembers`, `memberSet`, `homeOf`, `memberOf`, `readOwnSet` with `typeOnly`, `wantedMembers`; C++
  `readOwn`, `readOwnSet`), so `d.x`, `D::x`, `&D::x`, designators and mem-initializer-ids find the data member
  with no change in semantic analysis; type-only lookups find the hidden class: `struct x`, `x::` (in a class
  too, `memberTypes(c)`, C++ `Lookup::MemberTypes`), and qualified elaborated-type-specifiers, `struct A::x`
  (`inNs(s, types)`, C++ `InNsTypes`) and `struct D::x`, ill-formed when they find no type-name
  ([basic.lookup.elab]/2), with the member type's access (`State.memberTypeAccessible`). The innermost lookup
  reports the hidden class or enumeration (`Found.named`, in class scopes too), so a class declaration after a
  non-type of its name redeclares it or declares a new one (`hiddenType`, `classRedeclared` in both parsers, the
  same keys), an enum-specifier of a hidden enumeration is a second definition ([basic.def.odr]/2), and a
  member using-declarator names every declaration its search found ([namespace.udecl]/1, "merely ignored").
  Conflicts by kind: a type alias with any other declaration (unchanged), a class or an enumeration with a
  member of an anonymous union of its name (`State.anonMembers`, C++ `anonMembers`, cut by `restore`), two types
  of one name [basic.link]/11's (unchanged). No new event and no new read: every log of an accepted program is
  unchanged and the reuse theorem holds as it was. Bugs found and fixed: `int E; enum E { a };` at namespace
  and block scope and as members (`enum` and `enum class`), `enum E { E };` at namespace and block scope,
  `enum { E }; enum E { a };`, and `enum E { a }; int E();` were called ill-formed ("redeclaration of 'E'",
  "'E' redeclared as a function"; semantic analysis's conflicts went by any entity, now by kind); and the C++
  tool crashed on a member class defined twice (`struct S { struct x {}; struct x {}; };`): its index of
  classes kept the latest completion of a class, which made the first definition incomplete inside itself; it
  keeps the first now (`classIdx.done`). [I] [class.member.lookup]/6's `struct S { struct x {}; x a; int x; };`
  (ill-formed, no diagnostic required) is not diagnosed (MODEL 14). `Formal/Lookup.lean` (`keptMembers_same`,
  `memberSet_same`, `homeOf_same`, `inScope_class_same`) and `Formal/MemberLookup.lean` (`keptMembers_sub`,
  `keptMembers_one_kind`, `wantedMembers_types`, `kept_types`, `memberOf_same`) prove the cheap properties.
  Catalogue: `anonymous-union-member-beside-class`, `using-declarator-type-beside-member`,
  `class-named-like-parameter` (GCC), `parameter-hides-class-in-body` (Clang).
- [namespace.udecl]/8 after /11's hiding, and default member initializers as full-expressions of their own
  (S32, MODEL.md 11 and the default member initializer entries of 14): /8 is read literally for member functions,
  as S30 does for `operator=`: a base member function that /11 hides from the class's using-declarators is named
  by none, so two that would name it make no program ill-formed. The parser keeps /8 for the other declarations,
  telling member functions from data members and enumerators (all non-types in the log) by a list of their
  events beside the log (`State.memberFns`, C++ `Lookup::memberFns`, cut by `restore`); semantic analysis checks
  member functions at the closing brace, with the parser's message, at the second using-declarator
  (`checkUsingDuplicates`, sharing `usingHidden` with /14's check). The class search gives each declaration once
  when two using-declarators of a class name it ([basic.lookup.general]/3: `onceEach` in `membersOf`, C++
  `namedLater` in `readOwnSet` and `ownNamed`), so the lookup sets, homes, `Env.hide` and the candidates hold it
  once. No new event and no new read: rejected programs that are now accepted gain only the second
  using-declarator's `memberUsing` events, and the reuse theorem is unchanged. [intro.execution]/5: a default
  member initializer a constructor uses is a full-expression of its own, its temporaries destroyed before the next
  initialization ([class.temporary]/4): semantic analysis marks it in the lists of initializations
  (`TExpr.fullStart`, `TExpr.fullEnd`, C++ `TK::FullStart`, `TK::FullEnd`; `fullExpr` in
  `dmiInits.memberDefault` unless `copyList`), so the implicitly defined and defaulted default constructors
  performed in place, inherited constructors' plans and user-provided constructors' lists all have it, and the
  machine runs what the marks enclose in one `fullExprD` (`splitFull`, `fullItems`, C++ `itemLen`); one used by
  aggregate initialization ([dcl.init.aggr]/6) stays part of the enclosing full-expression; constant
  initialization is unchanged (`constInit`). Bugs found and fixed: the well-formed programs called ill-formed by
  /8 (`using A::f; using B::f;` with `D::f(int)` before, between or after them), and their variants (two bases,
  static functions, qualifiers, overload sets all hidden, further derived classes); `struct D { int y = S().v; M
  m; }; D d;` printing `ms` for `sm`, also with `D()`, `D d = D();`, nested, base class, virtual base class and
  array element objects, block variables with static storage duration and inherited constructors; and, in
  user-provided constructors, a braced default member initializer or mem-initializer of several steps (`A x =
  {S().v, S().v};`, `x{S().v, S().v}`) run as one full-expression per step (`cscs` for `ccss`): a mem-initializer
  of several steps is marked as one too (`fullSteps`). `Formal/MemberLookup.lean` (`onceEach_sub`,
  `onceEach_none`, `onceEach_keeps`, `checkUsingDuplicates_disjoint`, `checkUsingDuplicates_hidden`,
  `checkUsingDuplicates_all_hidden`) and `Formal/Construction.lean` (`unmarkFull_fullExpr`, `fullExpr_sublist`,
  `unmarkFull_fullSteps`, `unmarkFull_unmarked`, `memberDefault_dmi`, `splitFull_unmarked`, `fullItems_fullExpr`)
  prove the cheap properties. Catalogue: `using-declarator-hidden-duplicate` (Clang and GCC reject a repeated
  using-declarator whose functions are all hidden; possibly a Core issue), `using-declarator-ignored-class-duplicate`
  (Clang and GCC), `aggregate-default-member-initializer-temporary` (Clang), probes 3 and 4 of
  `using-declarator-function-duplicate`.
- The implementation's `<typeinfo>` and `dynamic_cast` to lvalue reference types (S33, DESIGN.md component 12
  and step 1, MODEL.md 12 and 14): every preprocessing token and every token of phases 5 and 6 carries its
  origin (`PP.Origin`, `pp::Origin`: the main file, a file of the program, a header of the implementation; a
  token from macro replacement the invocation's), the first piece of the source manager; renders and the
  preprocessor modes are unchanged. `lib/include/typeinfo` (with the internal `lib/include/__kijun/exception`
  for `std::exception`), written in the subset, defines `std::type_info`, `std::bad_cast`, `std::bad_typeid`
  with virtual destructors (Itanium sizes 16, 8, 8, 8) and `what()` strings libstdc++'s and libc++'s; its
  directory ends the angled search list of `run` and `events` only (`Config.forMode`, `pp::forMode`), found by
  the executable's location or `--lib-include`; an angled `#include` of another header of the library
  ([headers], [support.c.headers.general]) stops as not in the reference yet, naming it. By origin only:
  [namespace.std]/1's stop does not apply (`Parse.stdStop`), [using.headers]/3 is diagnosed, bare `noexcept`
  (`Parse.implNoexcept`, `Program.nothrowFns`, `TFun.nothrow`) and `type_info::operator==` are accepted, and
  the classes' member functions are the library's (`ClassDef.impl`, `Env.implFun`): their constant evaluation
  (constexpr in the draft; `Env.constImpl`, `Env.classify`), a call of `name`, `before` or `hash_code` (not
  defined) and `==`/`!=` on `type_info` stop as not in the reference yet. [except.spec]/5: a program's
  potentially-throwing override of `what()` is ill-formed. `dynamic_cast<T&>` (`dynCastRef`, `TExpr.dynCastRef`,
  C++ `TK::DynCastRef`): /1, /2 (an lvalue of a complete class type), /3 and /4 as the reference binding, /5;
  the machine runs S22's `dynCastPtr` on the address (glvalue messages) and on failure evaluates
  `Program.badCast`, the `throw std::bad_cast()` semantic analysis elaborates at the end by the class's keys
  (`Env.badCastClass`, no lookup; C++ in `DeclSink::end`, while the parser's state exists), which puts
  `std::bad_cast` in `Program.excClasses`. A program with such a cast that has not included `<typeinfo>` gets
  the library's unit: the header preprocessed on its own and translated after the program's last declaration
  (`translateWithLog`'s `lib`, C++ `parse`'s `programN`), the same keys and IDs as an `#include`, seen by no
  lookup of the program; a conflict with it (`int std;`) stops. Rvalue references, `typeid` ("a typeid
  expression is not in the reference yet") and `<exception>` stop. No new event, read or schema change: logs
  change only for programs that include the header or get the library's unit. Bugs found and fixed: the C++
  `finish` read the parser's lookup state after it was gone (a crash, as S22 found; `DeclSink::end`,
  `badCastCls`), and `typeid` was called a cast in the stop's message. `Formal/Headers.lean` (`forMode_pp`,
  `forMode_dirs`, `indexed_program`, `forMode_indexed`, `withOrigin_main`, `stdStop_program`, `stdStop_main`),
  `Formal/DynCast.lean` (`dynCastRef_ptr`, `dynCastRef_some`) and `Formal/Except.lean` (`badCast_thrown`,
  `badCast_matches_self`, `badCast_matches_base`) prove the cheap properties. Catalogue:
  `dynamic-cast-reference-prvalue`, `global-std-predeclared` (GCC).
- `typeid` (S34, DESIGN.md component 12, MODEL.md 14): `typeid ( type-id )` and `typeid ( expression )` in both
  parsers, [dcl.ambig.res]/2 as for `sizeof`, with the type-id `T()` (`Parse.fnTypeId`, C++ `Types::func`; other
  function types and parenthesized abstract declarators there stop); no new event or read. Semantic analysis:
  /8 by the keys of the implementation's `std::type_info` complete at the point (`Env.stdImplClass`,
  `typeInfoClass`), /2, /6, /7 (`typeidTy`); a glvalue of a polymorphic class is `TExpr.typeidDyn` (C++
  `TK::TypeidDyn`), evaluated, with /3's `*e` form recorded; otherwise `TExpr.typeInfo t` (C++ `TK::TypeInfo`), the
  operand an unevaluated operand whose prvalue is materialized for [class.temporary]/1. At the end semantic analysis
  decides the `type_info` objects (`Program.typeInfos`: one per cv-unqualified type a static `typeid` names, and every
  polymorphic class when a polymorphic `typeid` exists; `Obj.typeInfo`, C++ `Obj::ofTypeInfo`; constant-initialized
  first, `__name` the Itanium mangled name, the record of the dynamic type `std::type_info`'s, never destroyed) and
  `Program.badTypeid` (`throw std::bad_typeid()` by the class's keys, as `badCast`; C++ `Sema::typeInfoObjects` in
  `DeclSink::end`). The Itanium mangling of the subset's types is a pure module, `formal/Cxx/Sema/Mangle.lean`,
  mirrored by `src/lang/mangle.h` (builtin codes, `K`, `P`, `R`, `A`, `F`, `M`, nested names through named, unnamed and
  inline namespaces and classes, `St`, substitutions), every form checked against Clang and GCC; local and unnamed
  classes and enumerations stop (never a wrong name). The header defines `name()`, `operator==` (identity), `before`
  (byte by byte) and `hash_code` (FNV-1a) in the subset, which adds their events to the logs of programs that include
  it. `==`/`!=` on `type_info` are [over.match.oper]/3 (`eqOperator`, C++ `Sema::eqOperator`): member candidates,
  the rewritten candidates of /3.4 (rewrite targets, /4) and the synthesized reversed ones, the tie-breakers of
  [over.match.best.general]/2 in `Overload.lean` (`Rewrite`, `rewriteTie`, `betterOperator`; C++ `overload.h`),
  `!(x == y)` for a rewritten `!=`, and the call in operator notation with unsequenced operands (`TExpr.opCall`, C++
  `TK::OpCall`, ordered by the sequencing step). The machine: a static `typeid` is the table's object
  (`typeInfoLoc`); a polymorphic one checks S22's conditions with typeid's messages ([basic.life]/8,
  [class.base.init]/18, [class.cdtor]/5; `typeidClass`), reads the record and gives that class's object, and throws
  `Program.badTypeid` for /3's null pointer. Policy entries of component 12: one object per type, `name()` the
  mangled name, `before`'s collation, `hash_code`, the objects' dynamic type and their never being destroyed.
  `agreement.sh` runs programs with `typeid` under `--terminate-unwind full` too. S34 also took `sizeof(X())` for sizeof of a
  function type and called it ill-formed (with `unevaluated-prvalue-destructor`'s probe changed to `sizeof(X{})`); under
  the tracked draft that was wrong, sizeof's operand being a nofun-type-id (S47 fixed it). Bug found and fixed:
  `sizeof(void(*)(int))` was called ill-formed and stops now. `Formal/Typeid.lean` (`typeidTy_ref`, `typeidTy_const_array`, `typeidTy_idem`,
  `mangle_basic_injective`, `typeInfoTys_none`, `badTypeid_matches_self`, `badTypeid_matches_base`) and
  `Formal/Overload.lean` (`rewriteTie_asymm`, `betterOperator_asymm`, `selectOperator_correct`,
  `rewritten_not_better`, `betterOperator_plain`) prove the cheap properties. Catalogue: `sizeof-function-type` (GCC),
  `typeid-member-without-object` (GCC), `unevaluated-prvalue-destructor` (now Clang and GCC).
- Using-enum-declarations (S35, MODEL.md 2.1, 2.3, 3, 5 and 14): `using enum` using-enum-declarator `;` at namespace,
  block and class scope in both parsers (`Parse.usingEnumDeclaration`, `memberUsingEnumDeclaration`,
  `usingEnumDeclarator`), replacing S26's three stops. The declarator by type-only lookup ([enum.udecl]/1: `.typeOnly`,
  `inNs(s, types)`, `memberTypes(c)` with `State.memberTypeAccessible`), so a variable, function or data member of the
  name does not hide the enumeration and a typedef-name designates its enumeration; nothing found, a class, `int` or a
  namespace ill-formed with the rule in the message; a simple-template-id and a splice-type-specifier stop. It is
  equivalent to a using-declaration for each enumerator (/2): the parser reads the enumerators from the log with the
  new read `declsIn(scope)` (the `decl` events of the enumeration's scope, `enumScopeOf`), through the lookup
  `.enumerators s` (`Found.enumerators`; C++ `Lookup::Enumerators`, `Found.named`), and runs for each, in the order of
  the enumerator-list, the using-declarator `E::a` (`usingDeclarator`, `memberUsingDeclarator`, the tails of S26's and
  S27's using-declarations factored out): one `usingDecl` event, or in a class one `memberUsing` event with the
  member-declaration's access, per enumerator, no new event kind or field, schema read generated with no generator
  change. So lookup, member access (`s.orange`, `S::orange`, `p->orange`, derived classes), /8, /10 (both sentences,
  both orders; /4's example) and access are S26's and S27's, and semantic analysis needs no change for them. [I] the
  loci are immediately after the using-enum-declaration; [I] `using enum E;` where E's unscoped enumerators are bound
  names those same enumerators, no conflict, while another enumeration's unscoped enumerator of the name conflicts in
  either order (S26's host-scope reading extended to the scope an unscoped enumerator binds its name in, [dcl.enum]/12;
  candidate Core issue); [I] /14 adds no check beyond the enumeration's name's; [I] an enumeration without enumerators
  is equivalent to no using-declaration ([class.mem.general]/4 omits using-enum-declarations; candidate Core issue).
  Bugs found and fixed: [namespace.udecl]/3 called an enumerator of the class's own member enumeration not an
  enumerator (`struct S { enum E { a }; using E::a; };`, since S27; `Env.namesEnumerator`); an unqualified name found
  through a base class's member using-declarator naming a non-member enumerator was not access-checked (since S27;
  `Env.bound`); `for (using N::x; ;)` was accepted and `for (using namespace N; ;)` rejected with an internal message
  ([stmt.pre]/1). Every log of a program without a using-enum-declaration is unchanged. `Formal/Lookup.lean`
  (`declsIn_matches`, `enumerators_reads`, `enumerators_found`, `enumerators_mem`, `enumerators_complete`,
  `declsOf_usings_only`), `Formal/Entities.lean` (`usingEnumDeclaration_state`, `memberUsingEnumDeclaration_state`,
  `usingEnumDeclaration_tables`, `memberUsingEnumDeclaration_tables`, `usingDeclarator_state`,
  `memberUsingDeclarator_state`) and `Formal/Binding.lean` (`bound_without_using`, `bound_via_using`) prove the cheap
  properties. Catalogue: `using-enum-type-only-lookup`, `using-declarator-own-member-enumerator`,
  `using-declarator-enumerator-two-bases` (GCC), `using-enum-empty-duplicate`, `using-enum-declarator-duplicate`,
  `using-declarator-later-enumerator` (Clang), and probes 2 of `using-declarator-member-conflict` and
  `using-declarator-parameter-name`.
- Anonymous unions of namespaces, static ones of blocks, `static` at namespace scope (S36, MODEL.md 3 and 14): an
  anonymous union declared `static` in any namespace, or without it in a namespace with internal linkage
  (`State.internalNs`: unnamed, or within one), is a namespace-scope anonymous union variable, and `static union {
  ... };` in a block a block variable declared static ([class.union.anon]/2; [I] [dcl.stc]/1's exception for an
  empty init-declarator-list says "namespace scope" only, /2 is applied, candidate Core issue). Both parsers share
  the block form (`Parse.anonUnionVar`, C++ `anonUnionVar`): the members' `decl` events in the scope, its checks,
  `anonMembers`; no new event, read or schema field. Semantic analysis shares it too (`elabAnon`, `Env.bindAnon`;
  C++ `anonVar`): the variable of key `anon(cls)`, the members bound to it with static storage duration, a
  `TGlobal` initialized with the others in the order of the definitions ([basic.start.static]/2: zero-initialized,
  its first member active, constant-initialized by a constant default member initializer, else dynamic), or
  `block` with `TStmt.staticInit` ([stmt.dcl]/3); its destruction is trivial in the subset. `static` among the
  leading decl-specifiers (`takeStatic`, `staticScan`, `staticChecks`; C++ `staticAt`, `takeStaticDecl`, which moves
  the token instead of removing it), at namespace and block scope ([I] after a type name it stops), recorded as
  `VarDecl.static` and `FunDef.static` (C++ `isStatic`); ill-formed with the rule in the message: two
  storage-class-specifiers or `typedef` ([dcl.stc]/1), no init-declarator but an anonymous union (/1, /4), a static
  function in a block or a static parameter (/4), a member defined outside its class ([class.static.general]/2), a
  static anonymous union in a class ([class.union.anon]/2), `extern "C" static` ([dcl.link]/8), `static int main`
  ([basic.start.main]/3), `extern union { ... };` in a namespace with external linkage (/2; elsewhere `extern` stops).
  A function's linkage is its first declaration's (`FunSig.internal`: `static`, or a namespace with internal
  linkage), kept by redeclarations (`FunSig.redeclared`); `static` after a declaration giving external linkage is
  ill-formed ([dcl.stc]/6, `FunSig.linkageOk`; [I] [basic.link]/3's "explicitly declared static" read per entity,
  with /6's note and example); a static function gets no C language linkage, also when declared static before
  the linkage-specification ([dcl.link]/5, `cLinkageGiven`), so by /7 it is not one entity with another
  namespace's C function. The machine needed no change. Bugs found and fixed: a member of an anonymous union
  declared after a using-declarator naming a declaration of its name was accepted ([namespace.udecl]/10; blocks
  since S13/S26), and the reference dropped block-scope function declarations' signatures after the body
  (`Env.after`, `funs`), which the C++ tool kept. `Formal/Entities.lean` (`takeStatic_none`, `takeStatic_some`,
  `anonUnionOk_names`, `anonUnionVar_spec`, `bindAnon_vars`, `foldl_bindAnon`, `elabAnon_spec`,
  `cLinkageGiven_internal`, `cLinkageGiven_static`, `cLinkageGiven_external`, `redeclared_internal`,
  `linkageOk_static`, `linkageOk_not_static`) proves the cheap properties. Catalogue:
  `anonymous-union-unnamed-namespace` (GCC), `anonymous-union-internal-named-namespace` (Clang and GCC),
  `anonymous-union-member-enclosing-name` (GCC), `duplicate-storage-class-specifier`,
  `storage-class-without-declarator`, `using-declarator-anonymous-union-member` (Clang), `c-linkage-internal-static`
  (GCC; a separate entry, since Clang has `c-linkage-internal` but not this), and
  `union-variant-member-default-constructor` (Clang and GCC, P3074R7's [class.default.ctor]/2).
- The names of the `type_info` objects of local classes and enumerations and of unnamed member classes (S37,
  MODEL.md 3 and 14, DESIGN.md component 12): semantic analysis records, for each class or enumeration a
  statement of a function body declares and each block variable with static storage duration, the function
  whose body it is analyzing (`Env.fnHere`, `Env.locals`, `LocalEnt`, `Env.addLocal`; C++ `fnHere`, `locals`,
  `addLocal`), by `FunId`, so `Env.mangleCtx` (C++ `MangleCtx`) gives a local entity the parent
  `Mangle.Parent.fn f` and `Ctx.fn` the function's `FunEnc` from its key in the table of functions: its name
  (`operator=` the <operator-name> `aS`, `Mangle.funName`), namespace or class, parameter-type-list, `main`
  and C language linkage without parameter types (a C function without its namespace too), a member
  function's qualifiers, and `L` for a function declared `static` in a namespace with external linkage
  (`FunEnc.internal`); a member function of a local class has a <local-name> itself (`Mangle.encoding`,
  recursively). Unnamed member classes and enumerations are `Ut [<n>] _` (`Mangle.utName`, `unq`,
  `Ent.unnamed`), numbered by their class's events in the log (`Env.unnamedOf`, `Env.unnamedIndex`: the
  `classDecl`s with that `outer`, anonymous unions counted as Clang and GCC count them, and the first events of
  the unnamed enumerations analysis met as members, `EnumInfo.outer`). Every form was probed with Clang 21 and
  GCC 16 (MODEL.md 14 quotes them); those on which they differ stop with a message that names the case: a
  local entity whose function declares another local class, enumeration or static block variable of its name
  (the discriminator: Clang numbers in the order it mangles, counting static variables, GCC in lexical order,
  not counting them; `Env.localsNamed`), a constructor's or destructor's (`C1`/`C4`, `D1`/`D4`), a function of
  an unnamed namespace's (GCC's `L`), a static function's declared in a linkage-specification
  (`FunSig.cSpec`; GCC's C language linkage), an unnamed class or enumeration of a namespace, of a block, of
  a local class or of a class of an unnamed namespace (Clang's `$_<n>`). The stop's message no longer says
  "not checked against Clang and GCC" except for an array of unknown bound. C++ `ClassFwd` statements now
  carry their class. No new event, read or schema field: every log is unchanged, and so are the outcomes and
  messages of every program but the two that stopped on these names (`later-typeid-local-class.cpp`, now
  `typeid-local-class.cpp`; `later-typeid-unnamed-class.cpp`, its message narrower). No bug of earlier steps
  was found; during development the unnamed members of a class of an unnamed namespace were named as GCC
  names them until a probe showed Clang's `$_<n>` (now a stop). `Formal/LocalName.lean` (`entName_global`, `entName_ns`, `entName_not_local`,
  `mangleCtx_cls_global`, `mangleCtx_cls_ns`, `mangleCtx_cls_member` and the `enm` ones, `addLocal_none`,
  `addLocal_some`, `localsNamed_two`, `mangleCtx_cls_local_dup`, `mangleCtx_enm_local_dup`,
  `mangleCtx_cls_local`, `unnamedIndex_lt`, `unnamedIndex_ne`, `utName_zero`, `utName_one`, `funName_assign`)
  proves the cheap properties.
- Classes and enumerations defined in typedef declarations, and typedef names for linkage purposes (S38,
  MODEL.md 3 and 14, DESIGN.md component 12): a typedef declaration whose decl-specifier-seq starts with a
  class-specifier or an enum-specifier, named or unnamed, at namespace, block and class scope, `typedef` before
  the specifier or right after it (`struct { } typedef T;`; a second one ill-formed, [dcl.spec.general]/2), in
  both parsers (`Parse.typedefDefines`, `typedefDefinition`, `aliasDeclarators`, `aliasOne`; an unnamed class
  with a base-clause only there, `startsUnnamedBase`): the start-of-declaration path defines the class or
  enumeration with its events, keys and conflicts unchanged, then the declarators declare type aliases of its
  type. The typedef name for linkage purposes ([dcl.typedef]/4) is the first typedef-name of the declaration
  whose type is the class or enumeration itself (`linkageName`; C++ in `aliasDeclarators`), none if every
  declarator gives a pointer, array or other type; the parser records it on the definition (`ClassDef.linkName`
  with its declarator's line, `EnumDef.linkName`), semantic analysis on the entity (`ClassInfo.linkName`,
  `EnumInfo.linkName`). The key stays `unnamed(first event)`: within one translation unit every typedef
  declaration that defines an unnamed class defines a new one, and two that would give two of them one name
  in one scope are ill-formed ([basic.scope.scope]/6), so the key gives [basic.link]/8's entities; MODEL 3's
  [I] on `T` is rewritten (only several translation units would need `T` in the key and a read-ahead). No
  event, read or schema field: every log of a program that did not stop on such a typedef is unchanged.
  [dcl.typedef]/5 is semantic analysis's, at each class's definition (`linkageViolation`, `linkageError`,
  `Env.linkRoot`; C++ `linkageViolation`, `linkRoot`): member functions, static data members, type aliases
  (`ClassDef.typeAliases`), base classes and default member initializers, on an unnamed class with a typedef
  name for linkage purposes and each member class recursively (`Env.linkedBy` while one defined in it is
  analyzed, `ClassInfo.linkRoot` for one defined outside it), at the typedef-name's line, the rule in the
  message; [I] the enumerators of an unscoped member enumeration, members of the class ([class.mem.general]/5),
  are part of declaring the member enumeration (candidate Core issue); using-declarations, using-enum-declarations,
  unnamed bit-fields and anonymous unions are allowed ([class.mem.general]/4, /6). Mangling (`Env.mangleCtx`, C++
  `MangleCtx::linked`; nothing new in `Mangle.lean`): such a class or enumeration is named by its typedef name for
  linkage purposes at namespace scope (unnamed namespaces included), as a member (of local classes and classes of
  unnamed namespaces too, lifting S37's stops there) and locally, left out of its class's `Ut` numbering
  (`Env.unnamedOf`, C++ `unnamedIndex`), every form checked against Clang 21 and GCC 16; a local one stops when its
  function declares another local unnamed class or enumeration with one (Clang numbers them together in the order
  it mangles them, GCC by name; `LocalEnt.linked`), and S37's discriminator stop counts it by its typedef name.
  [I] An unnamed class or enumeration defined in an alias-declaration stops in both parsers, a named one too:
  [dcl.typedef]/2 against /4's "typedef declaration", Clang naming it by the alias (`1U`) and GCC not
  (`8._anon_3`); candidate Core issue. `typedef const struct { } CT;` keeps its stop. No bug of earlier steps was
  found; the planner's note that Clang is silent on /5's recursive case does not hold for Clang 21 (it warns).
  `Formal/TypedefLink.lean` (`linkageName_first`, `linkageName_none`, `linkageName_mem`, `linkageError_none_root`,
  `linkageError_ok`, `linkRoot_none`, `unnamedOf_mem`, `mangleCtx_cls_member_unlinked`,
  `mangleCtx_cls_member_linked`, `mangleCtx_cls_linked_global`, `mangleCtx_enm_member_unlinked`,
  `mangleCtx_enm_member_linked`) proves the cheap properties. Catalogue: `typedef-linkage-non-c-class` (Clang and
  GCC accept /5's violations with a warning, 14 probes), `typedef-type-definition-without-declarator` (Clang and
  GCC), `duplicate-typedef-specifier` (Clang), probes 2 and 3 of `typedef-without-declarator`.
- Type aliases of const-qualified types and classes and enumerations defined after `const` (S39, MODEL.md 3
  and 14, DESIGN.md component 12): a type name's declaration holds the top-level const of the type it denotes
  (`Lookup.Kind.type t typedef const`, C++ `Kind::cq`, `Found::cq`; the log prints `typedef(const int)`, only
  when set, so every earlier log is unchanged; no schema change), decided by `Parse.aliasType` (an array's
  const is in its elements, [basic.type.qualifier]/3; a reference has none, [dcl.ref]/1), for typedef
  declarations and alias-declarations at namespace, block and class scope, `aliasOne`'s stop removed; a
  redeclaration denotes the same type, its const included ([basic.scope.scope]/6), and `kindsConflict`,
  `Kind.sameEntity` and `Found.sameDecls` compare it. `declSpecs` over a typedef-name (`typeNamed`,
  `qualifiedType`) gives the alias's const with its own, redundant ones ignored ([dcl.type.cv]/1), and `const`
  over an array type in its elements (`qualify`, `constOver`; `arraySuffix` makes an array of arrays of const
  elements an array of const elements, `elemConst`), so an alias of `const T` gives what writing `const T`
  gives, stops included. Ignored by the draft: base-specifiers and mem-initializer-ids
  ([class.derived.general]/2), nested-name-specifiers and `using enum` ([I], MODEL 3), `sizeof`, `alignof`,
  `typeid` ([expr.typeid]/7) and parameter-type-lists ([dcl.fct]/5: `f(int)` and `f(CI)` one function,
  `Z1fiE1L`). A class prvalue keeps its const ([expr.type]/2, `Elab.prvalueConst`): casts and functional
  notation to `const S` (`Expr.braceCast`, `.valueInit`, `.ctorCall` carry it; C++ `Expr::tyConst`) and calls
  of functions returning `const S` (`FunDef.retConst`, `MethodDef.retConst`, `Stmt.funDecl`, `FunSig`,
  `MethodInfo`, `AssignInfo`, `Virtual`; `callResult`), whose return type's const is part of the function type
  ([dcl.fct]/1) on redeclaration, definitions outside the class and overriding ([class.virtual]/8); `typeid`
  of a function type with a const-qualified return type stops. A class-specifier or an enum-specifier may follow
  `const`, `typedef` or both, in either order, and precede `const`, `typedef` or both, in typedef declarations,
  simple-declarations and member-declarations (`Parse.leadingDefines`, `trailingConst`, `typedefDefinition`;
  C++ `leading`, `trailingConst`), with its events, keys and conflicts unchanged; `const` with no declarator is
  ill-formed ([dcl.type.cv]/1, `cvNoDeclarator`). `linkageName` compares the declarator's const: a typedef-name
  of type `const C` is no typedef name for linkage purposes ([dcl.typedef]/4), so `typedef const struct { }
  CT;` keeps S37's stop for its name (Clang `3$_0`, GCC `8._anon_0`) and [dcl.typedef]/5 does not apply; a
  member one is numbered with the class's unnamed members (`N1OUt1_E`). Bugs of earlier steps found and fixed,
  in both tools: `const` over an array typedef-name was dropped (`typedef char CA[5]; const CA a = {0}; a[0] =
  1;`, [basic.type.qualifier]/3's example, and `typedef const A CA;`); `static_cast<const S>(s)` and `(const
  S)s` were prvalues of type `S` (a non-const member function or `=` on them accepted); a return type `const S`
  was dropped (`g().f()`, `g() = t` accepted), and `const T` and `T` return types were one type on
  redeclaration, outside the class and on overriding, and `const int main()` ran (now the stop of other forms
  of `main`); `struct S { } const;` was accepted; a parameter of array type through a typedef-name was not
  adjusted to a pointer ([dcl.fct]/5; it stops now, as a spelled one does). No earlier test had any of them:
  every earlier outcome, message and log is unchanged but `later-typedef-const-class.cpp`'s (now
  `typedef-const-class-unnamed.cpp`, running). `Formal/ConstAlias.lean` (`qualify_false`, `qualify_not_array`,
  `qualify_array`, `alias_as_spelled`, `alias_ref`, `constOver_idem`, `elemConst_constOver`, `topConst_false`,
  `kindsConflict_unqualified`, `printKind_unqualified`, `sameEntity_unqualified`, `prvalueConst_not_class`,
  `callResult_class`, `callResult_unqualified`) and `Formal/TypedefLink.lean` (`linkageName_const`,
  `linkageName_unqualified`, S38's three restated) prove the cheap properties. Catalogue:
  `cv-qualifier-without-declarator`, `duplicate-cv-qualifier` (Clang), `const-anonymous-union` (Clang and GCC).
- constexpr and inline variables (S40, MODEL.md 3, 9.2 and 14, DESIGN.md step 5): `constexpr` and `inline` among
  the leading keywords of a declaration at namespace and block scope, in any order with `const`, `static`, the
  type keywords and `typedef` (`Parse.takeSpecs`, `leadingSpecs`, `specChecks`; C++ `takeSpecsDecl`, rotating the
  tokens), so classes and enumerations defined after them keep their events, keys and conflicts; `constexpr`
  in member-declarations (`specs`). Ill-formed with the rule in the message: a second one ([dcl.spec.general]/2),
  either with `typedef`, `constexpr extern` without an initializer ([basic.def]/2), either without a
  declarator after a class or enumeration (`definedSpecChecks`), `inline` in a block or on a parameter, `constexpr`
  on a parameter or a non-static data member ([dcl.constexpr]/1), `constexpr`/`inline` `main`
  ([basic.start.main]/3); constexpr functions, constructors and destructors stop. `VarDecl.constexpr`, `.inline`
  (C++ `isConstexpr`, `isInline`); a constexpr object const as if `const` were spelled (`constexprObj`,
  `withSpecs`). [dcl.constexpr]/6 in semantic analysis: initialized (or const-default-constructible, [I]),
  literal type (`Env.literal`: implicitly declared and defaulted special members constexpr, user-provided ones
  never), constant-initializable by one classification, `constexprVerdict` (constant by `constInit` or
  `constInitCx`: copies of constant objects, automatic addresses for automatic variables, [expr.const.init]/2,
  /3; ill-formed by `whyNot` for a call of the program's functions, the read of a variable not usable in
  constant expressions, `Env.potential`, a throw, a modification, undefined behavior, a non-active union
  member, an automatic address in a static variable, [expr.const.init]/4; otherwise not in the reference yet),
  constant destruction trivially ([I]). A constexpr variable is constant-initialized (`Env.cxVars`,
  `Env.classify`) and usable in constant expressions: its values in `Env.consts` by the paths of their scalars
  (`constVals`; `constPath` through members and bases, `constCell` through arrays, classes and a union's active
  member; C++ `Const` with `constCells`), others in `Env.unread`, whose reads in constant expressions stop
  (`Env.constImpl`); `odrUses`' `usable` includes them. Static constexpr data members are implicitly inline, a
  redundant redeclaration outside the class accepted ([depr.static.constexpr], `StaticInfo.constexpr`). Inline
  functions (`FunDef.inline`, `FunSig.inline`): [dcl.inline]/4, [basic.def.odr]/13's message. `typedef` after
  other leading decl-specifiers is moved first (`typedefFirst`). A class or enumeration in a for statement's
  init-statement is defined in its block scope, its `type_info` name a local entity's (S37). No event, read or
  schema field. Bugs of earlier steps found and fixed: a block static's constant initializer reading an automatic
  variable read it before it existed (`Env.foldInit` writes literals); a for init-statement with two
  init-declarators ran them in a scope of their own in the reference's machine; a C-style or functional cast
  casting away constness was called ill-formed (now a stop, `castsAwayConst`). `Formal/ConstexprVar.lean`
  (`takeSpecs_none`, `leadingSpecs_none`, `withSpecs_plain`, `constexprObj_scalar`, `constexprObj_array`,
  `constexprObj_ref`, `typedefFirst_none`, `typedefFirst_first`, `leadingDefines_typedef_const`, `constexprVerdict_constInit`, `constexprVerdict_some`, `whyNot_call`,
  `whyNot_read`, `whyNot_throw`, `constCell_scalar`, `constCell_array`) proves the cheap properties. Catalogue:
  `constexpr-automatic-reference` (Clang and GCC, P2686R5, 3 probes), `duplicate-constexpr-specifier`,
  `duplicate-inline-specifier` (Clang), `inline-after-definition`, `inline-block-function`,
  `constexpr-enum-out-of-range`, `constexpr-polymorphic-value-initialization`, `constexpr-value-initialization-dmi`
  (GCC), probe 2 of `constexpr-virtual-base` (Clang).
- Constant values of pointers, references and pointers to data members, static_assert-declarations, and decl-specifiers
  after a type name (S41, MODEL.md 2.1, 3, 9.2 and 14, DESIGN.md step 5). Constant evaluation has address values:
  `constPtr`, `constPath`, mutual with `constEval` and `constMemPtr` (Elab.lean; C++ `Sema::constPtr`, `constPath`):
  a glvalue designates a `CLoc` (a root, `CRoot`: a variable or a temporary a reference extends with its storage
  duration, a string literal object, a `type_info` object; and the path of a subobject or element, base class
  subobjects first), through variables, members, non-virtual bases, indirection (`*p`, `p[i]`, `p->m`, references,
  kept as the pointer to what they refer to) and `E1.*E2` (`MemPtr.apply`; C++ `memptr::apply`, new); a pointer is a
  `CPtr` (null, or the element `i` of an array object of `n` elements at a path, `i = n` past the end, an object that
  is not an array element a single-element array, [expr.add]/4); a constant object's scalars are `CVal`s (integer,
  pointer, member pointer value) by their paths in `Consts.vals`, keyed by `Obj` so temporaries too, and
  `Consts.types` has every variable's and temporary's type (`Env.consts` is now a structure; C++ `Const` with `val`,
  `cvals`, `objTypes`). Pointers compare by `cmpPtr` ([expr.eq]/4: by byte offsets in one complete object, unequal
  between two, [expr.eq]/4.1's start-against-past-the-end case unspecified; [expr.rel]/4's order of subscripts and
  of two non-static data members of a non-union class, unspecified otherwise), pointer arithmetic and differences
  within one array object, conversion to bool; member pointers as S18's. `NotConstant` gains `unspecified` and
  `unknownRef` ([expr.const.core]/9: a reference not usable in constant expressions binds an unspecified object);
  undefined indirection (null, past the end) and arithmetic are `undefined`. [I] Comparisons of two pointers into
  string literal objects (potentially non-unique, `p == p` included) and of `type_info` addresses, and values
  pointing to objects with automatic storage duration (whose representability depends on the point of use), are
  `unknown`: a variable holding one stays in `Env.unread`. References are potentially-constant ([expr.const.init]/6):
  one declared with an initializer is classified as a constexpr initializer is (`Env.potentialRef`), usable in
  constant expressions when constant-initialized, its value and its temporary's kept (`Env.storeConst`), and not
  odr-used ([basic.def.odr]/5). `constInit` accepts every pointer value `constPtr` finds that is null or points into
  an object with static storage duration, so reads of constexpr pointers and usable references, pointer arithmetic
  and `&*p` are constant initialization ([basic.start.static]/2), and folded block statics write pointers as
  expressions (`Env.litOfVal`, C++ `litOfVal`). static_assert-declarations ([dcl.pre]/1, /12, /13) at namespace,
  block and class scope in both parsers (`Parse.staticAssertDecl`, C++ `staticAssertDecl`; `StaticAssert`,
  `TopDecl.staticAssert`, `Stmt.staticAssert`, `ClassDef.asserts` with their places; C++ `StaticAssertD`,
  `Ast.asserts`, `Ast.text`): the message an unevaluated-string (an encoding-prefix ill-formed, numeric and
  conditional escape sequences ill-formed by [lex.string.uneval]/2, `StrLit.escapes` in both lexers), an expression
  message a stop, not an init-statement ([stmt.pre]/1); semantic analysis at its place (`Env.staticAssert`,
  `staticAssertVerdict`, `Env.classAsserts` at each member's place; C++ `staticAssert` in `elabItems`' `reach`):
  the condition contextually converted to bool, false failing with the message's text, a rule ill-formed, `unknown`
  a stop; no event. Decl-specifiers after a type name ([dcl.spec.general]/1): `static`, `constexpr` and `inline`
  after a type name, a qualified name or a class-specifier, enum-specifier or elaborated-type-specifier move first
  with the `typedef` and storage-class-specifiers among them (`Parse.specsFirst`, `movedSpecifiers`, `movedWith`; C++
  `specsFirst`), at namespace and block scope, for parameters, and in member-declarations after any keyword too; a
  class or enumeration defined after `static`, `inline`, `constexpr` (with `const`) in a member-declaration
  (`memberDefSpecs`, `memberDefChecks`); `inline` on the declaration directly contained in a linkage-specification
  ([dcl.link]/8, [dcl.inline]/4). No event, read or schema field. Bugs of earlier steps found and fixed, in both tools:
  `int* q = a + 3;`, pointer arithmetic on a static array, and `int* q = &r;` for a reference `r` to a static object
  were dynamic initialization, now constant initialization (observable in the order of initialization:
  `constexpr-pointer-order-arithmetic.cpp`, `constexpr-reference-order-of-initialization.cpp`); `extern "C" int x =
  1;` was called ill-formed ("expected '('"), now a stop (variables in a linkage-specification). Every earlier outcome,
  message and log is unchanged but those of the four `later-` programs of static_assert and constexpr reads and the
  four of decl-specifier order, which run. `Formal/ConstValue.lean` (`staticAssertVerdict_ok`,
  `staticAssertVerdict_error`, `constPath_var`, `constPath_deref_addr_var`, `constPath_deref_addr_member`,
  `constPath_reference`, `add_within`, `add_null`, `diff_add`, `cmpPtr_null`, `ptrCmpResult_eq_ne`) and
  `Formal/SpecOrder.lean` (`specsFirst_go_moved`, `specsFirst_shape`, `specsFirst_punct`) prove the cheap properties;
  `Formal/ConstexprVar.lean`'s `whyNot_read` and `constCell_scalar` restated. Catalogue: `unevaluated-string-numeric-escape`,
  `constexpr-pointer-arithmetic-out-of-bounds`, `constexpr-pointer-base-subobject-order`,
  `constexpr-reference-class-temporary`, `c-linkage-inline-namespace-definition` (GCC), `static-assert-message-not-constant`
  (Clang), `address-past-the-end-subscript-constant` (Clang and GCC), probes of `float-overflow-constant`,
  `duplicate-constexpr-specifier`, `duplicate-storage-class-specifier`, `storage-class-without-declarator` and
  `inline-after-definition`.
- const_cast, casts in C-style and functional notation that cast away constness, and modifications of const objects
  (S42, MODEL.md 9.1, 9.2 and 14, DESIGN.md step 5): `const_cast < type-id > ( expression )` in both parsers
  (`CastKind.const`, C++ `EKind::ConstCast`); `reinterpret_cast` stops naming itself. Semantic analysis
  (`Elab.constCast`, C++ `Sema::constCast`): [expr.const.cast]/1 (an lvalue for an lvalue reference type, else a
  prvalue after the lvalue-to-rvalue, array-to-pointer and function-to-pointer conversions; no other conversion,
  ill-formed with the rule in the message), /3 by [conv.qual]'s decompositions (`Overload.constCastable`,
  `objectPtr`, `similar`), /4 for `const_cast<T2&>` of an lvalue, a bit-field a stop ([I], candidate Core issue); the
  result the operand's prvalue or glvalue with the target's type and const, no new node. /6, casting away constness,
  is `Overload.castsAwayConst` (`compose`, `qualConv`), /7 through pointers (`Elab.castAway`). [expr.cast]/4
  (`Elab.castExpr`, C++ `Sema::castExpr`): a cast that casts away no constness is `staticCast`, S40's code without
  its stop (`castExpr_not_away`); one that does is a const_cast if that applies, else a static_cast to the target
  with the operand's const at each level (`Overload.addConstOf`; [I] the only intermediate type the subset can write)
  followed by a const_cast, with the static_cast's diagnostics and inaccessible bases; a conversion no static_cast
  performs is a reinterpret_cast where [expr.reinterpret.cast] lists it (`reinterpretable`), which stops. Const
  objects ([basic.type.qualifier]/1, [dcl.type.cv]/4): semantic analysis records the complete ones
  (`Program.constObjs`: variables of const-qualified types or arrays of const elements, parameters, handlers'
  variables, block statics, static members, the temporaries a reference to const binds and extends, `type_info`
  objects; `Env.markConst`, `constObject`; C++ `Sema::markConst`), the temporaries of full-expressions that are
  (`TExpr.constObj`, C++ `TK::ConstObj`, `tempOf`: a parameter's reference to const, a const class prvalue
  materialized) and the const members of each class (`ClassLayout.constMembers`, C++ `Layouts::constIdx`); string
  literal objects are const by their type, the exception object never ([except.throw]/3). The machine makes an
  allocation const at the end of its initialization (`Alloc.const`, `markConst`, `setConst`), and `writeAt`, every
  modification's path (assignment, compound assignment, `++`, `--`, trivial and user-provided assignment operators,
  union member activation by assignment), is undefined by [dcl.type.cv]/4 for a subobject of a const complete object
  or below a const member whose most derived object (`mostDerivedAt`, an array element of class type being one) is
  constructed or has no state (`constSettled`, `constMemberAlong`, `constInEffect`): not during the constructors
  ([class.ctor.general]/4, a delegating constructor's body and the functions they call included) and destructors
  ([class.dtor]/5) of a const object, each element of a const array, or a const member of class type. [I] A const
  member of non-class type is const from its initialization, also in its class's constructor body (Clang and GCC
  agree); [I] an object with no construction state is const from the end of its initialization (a member of a const
  aggregate modified during the aggregate initialization of a later member is defined; GCC's constant evaluator
  rejects it). Constant evaluation is unchanged (`int* g = const_cast<int*>(&c);` is constant initialization). No
  event, read or schema field: every log is unchanged but `cast-away-const.cpp`'s (was `later-cast-away-const.cpp`),
  and before S42 no program could reach the check (the snapshot of both tools is otherwise unchanged). Bugs of earlier
  steps found and fixed, in both tools: casts in C-style and functional notation that are reinterpret_casts were
  called ill-formed (`(long*)&i`, `(long)&i`, `(S*)&i`, `(int*)1`, an enumeration to a pointer, `(long)nullptr`,
  between pointers to data members of different types or to unrelated incomplete classes; they stop now,
  `later-cast-reinterpret-*.cpp`); `(const int**)q` for `int** q` was called ill-formed (it casts away constness by
  /6, which the old definition missed: a const_cast, which runs). The comment citing [expr.const.cast]/8 for casting
  away constness now cites /6. `Formal/ConstCast.lean` (`constCastable_refl`, `constCastable_symm`,
  `castsAwayConst_self`, `castsAwayConst_drop`, `castsAwayConst_of_old`, `castExpr_static`, `castExpr_not_away`,
  `constCast_value`, `constMemberAlong_none`, `constInEffect_none`, `constInEffect_underway`) proves the cheap
  properties. Catalogue: `const-object-trivial-assignment-constant`, `const-aggregate-initialization-modification-constant`
  (GCC).
- Casts to reference types that bind a temporary and lifetime extension by [class.temporary]/6's forms (S43, MODEL.md
  9.1, 9.2 and 14, DESIGN.md step 5): `static_cast<T&>(E)` that does not bind directly is [expr.static.cast]/5's
  `T t(E);`, `bindRefWith` with the new `RefUse.cast` (C++ `RefUse::Cast`; `bindRefWith` is `bindRefOf` on
  `refOperand`): the full-expression's temporary, a const object (`TExpr.constObj`, [dcl.init.ref]/5's `cv1 T4`), the
  result an lvalue designating it; user-defined conversions as [dcl.init.ref]/5.4.1; a reference to non-const that does
  not bind directly ill-formed with today's message, /2's prvalue of a base class through /5. C-style and functional
  notation the same (`castExpr`); one to a reference to non-const that a static_cast followed by a const_cast performs
  by binding a temporary or an rvalue (`(int&)1`, `(S&)CS{1}`, `(int&)l` for a `long l`) stops, [I] CWG 2878 (open),
  well-formed by the letter of [expr.cast]/4 (catalogue `cstyle-cast-reference-temporary`, Clang and GCC;
  `cstyle-cast-reference-const-prvalue`, Clang). Functional notation with a braced-init-list to a reference type is
  [expr.type.conv]/2 with [dcl.init.list]/3.9, /3.10 (`braceCast`). Lifetime extension: semantic analysis replaces each
  temporary a reference extends by `TExpr.extend tmp static ty v` (C++ `TK::Extend`) in the reference's initializer
  (`extendRoots`, C++ `Sema::extendRoots`): member access, base class subobjects, subscripts of an array operand,
  `.*`, a comma's right operand, either operand of a glvalue conditional (a temporary ID each), static_cast,
  const_cast and dynamic_cast results and functional notation with a braced-init-list; not `*&`; a static downcast
  stops (`Extended.unsure`, its tree that of `*static_cast<D*>(&x)` too). The machine creates the temporary where the
  initializer evaluates it, only the evaluated operand's of a conditional, and the declaration owns it
  (`State.extended`, `extendedBy`; C++ `extended`, `extendedBy`): destroyed with the reference in a block, just after
  the variable at termination ([class.temporary]/11, [basic.start.term]/4), and on an exception leaving the
  initialization; a reference read before its initialization completes is [basic.life]/3, /5's (`readAt`). The
  returned reference ([stmt.return]/6), mem-initializers ([class.base.init]/8) and default member initializers (/13)
  also see a cast's lvalue that designates a temporary (`boundTemp`). [I] The temporary a cast materializes for its
  invented variable is extended also after a standard or user-defined conversion (the example's
  `static_cast<const int&>(0)` reading; CWG 2666; Clang and GCC agree). Constant evaluation: `constPath` of `extend`,
  `reachedExtends`/`extendedInits` (the temporaries the reference's evaluation reaches, judged with it and by
  `TGlobal.classify`), `Consts.unusable` and `NotConstant.readTemp` for a temporary not of a const-qualified type
  ([expr.const.init]/8), a scalar temporary created within the evaluation read as its prvalue's value; a class one
  stops. No event, read or schema field: every log is unchanged. Bugs of earlier steps found and fixed, in both
  tools: [expr.cond]/5 gave a prvalue for two xvalues of a non-class type (`const int& r = g ? S{1}.v : S{2}.v;`
  exited 16 for 61, S5); the temporary a reference extends was declared first as a full-expression of its own, so
  `const int& r = S{{T{5}.v, 0}}.a[f()];` destroyed `T{5}` before calling `f()` (S11); `const S& r{1};` for an
  aggregate `S` was called ill-formed ([dcl.init.list]/3.10); the `D` temporary of `const B& r = D{};` was not a
  const object (S42); reads of a temporary not of a const-qualified type that a usable reference extends were
  constant (`constexpr const int& r = S{3}.v; static_assert(r == 3);` accepted, S41). Every earlier outcome, message
  and log is unchanged. `Formal/RefTemp.lean` (`extendRoots_old`, `extendRoots_comma`, `extendRoots_cond_left`,
  `boundTemp_var`, `boundTemp_old`, `bindRefWith_cast_direct`, `bindRefWith_cast_temp`, `condGlvalue_lvalue`,
  `condGlvalue_class_xvalue`, `condGlvalue_prvalue`, `refPrvalue_*`, `constEval_load_temp`) proves the cheap
  properties. Catalogue: `functional-braced-reference-temporary`, `dynamic-cast-lifetime-extension` (GCC),
  `cstyle-cast-reference-temporary` (Clang and GCC), `cstyle-cast-reference-const-prvalue` (Clang), probes 2 of
  `meminit-reference-temporary` and `dmi-reference-temporary`.
- Reference members of aggregates bound to temporaries and the reference downcast of a temporary (S44, MODEL.md 9.1,
  9.2 and 14, DESIGN.md step 5): a static_cast to a reference to a derived class is a node of its own,
  `TExpr.downcastRef` (C++ `TK::DowncastRef`), used as `deref (downcastRef _ _ (addr _))` where S43 had `downcast`,
  evaluated as the pointer's downcast (`evalR_downcastRef`), so [class.temporary]/6's cast bullet extends the complete
  object while `*static_cast<D*>(&x)` extends nothing; `Extended.unsure` and its three stops are gone (`boundTemp` is a
  `Bool`). `RefUse.member` binds a temporary as `RefUse.cast` does, and the owner of the aggregate decides its lifetime
  ([class.temporary]/6 and its second note): `extendInits`/`extendObject` (C++ `Sema::extendInits`, `extendObject`;
  `extendStep`) walk an object's initializations, the reference members' glvalues by `extendRoots` (whose new
  `ExtendSub` walks each extended temporary's value, so recursively; `ExtendSub.keep` for yes/no questions) and the
  class prvalues, prvalue conditionals and commas that initialize a subobject in place, never a constructor's arguments
  or a default member initializer's full-expression; a variable owns the `TExpr.extend`s (block, namespace scope, block
  statics: `.staticInit` now owns them in both machines), a reference variable's extended temporary too, and the return
  statement ([stmt.return]/6, `bindsTemp`, replacing `Env.inReturn`), a mem-initializer and a default member
  initializer ([class.base.init]/8, /13, `initsBindTemp`; [I] the member's own reference members count) are ill-formed;
  a by-value parameter (`Env.paramValue`) and the exception object stop, naming the case. Narrowing to the temporary's
  type is ill-formed and a braced reference member is [dcl.init.list]/3.9 or /3.10. Constant evaluation:
  `reachedExtends` enters extended temporaries' values and `build`s, so `constexpr T t{1}; static_assert(t.m == 1);`
  and `T t{1};` as constant initialization work. [I] The temporary a block variable's reference member binds is
  destroyed after the variable (candidate Core issue on /11's "created"; GCC destroys it before). No event, read or
  schema field: every log is unchanged, and the snapshot of both tools on every earlier program and probe is unchanged
  but the two `later-` programs this step lifts (now `temp-extend-downcast.cpp`, `cast-ref-temp-aggregate-member.cpp`).
  Bugs of earlier steps found and fixed, in both tools: `return T0{id(T0{M{1}}.m)};` was called ill-formed by
  `inReturn` (since the first step); a reference member's braced initializer always bound its one element (`W
  x{{M{1}}};` and `I d{{}};` called ill-formed); `Q q(M{1});` was taken for a function declaration and called
  ill-formed ("expected ')'", [dcl.ambig.res]/1, `Parse.startsParams`). `Formal/AggRef.lean`
  (`extendRoots_downcast_ptr`, `boundTemp_downcast_ptr`, `extendRoots_downcastRef`, `boundTemp_downcastRef`,
  `evalR_downcastRef`, `extendObject_other`, `extendStep_plain`, `extendStep_fold`, `extendInits_plain`,
  `extendRoots_ids`, `extendRoots_ids_nodup`) proves the cheap properties; `Formal/RefTemp.lean` restated for
  `ExtendSub.keep`. Catalogue: `aggregate-reference-member-destruction-order`, `aggregate-conditional-lifetime-extension`,
  `downcast-lifetime-extension`, `pointer-downcast-lifetime-extension` (GCC), `aggregate-prvalue-lifetime-extension`
  (Clang), `aggregate-comma-prvalue-lifetime-extension`, `return-reference-member-temporary-prvalue`,
  `meminit-aggregate-prvalue-reference-temporary`, `dmi-aggregate-reference-temporary` (Clang and GCC), probe 3 of
  `meminit-reference-temporary`, probes 3 and 4 of `constexpr-reference-class-temporary`, probe 4 of
  `constexpr-automatic-reference`.
- Owners of temporaries bound to reference members of by-value parameters and of the exception object (S45, MODEL.md
  9.1 and 14, DESIGN.md component 1 and step 5): `Env.paramValue` (every argument conversion: functions, member
  functions, constructors, inherited constructors, assignment operators) and the throw-expression walk the
  initialization by `ownedExtends` (S44's `extendObject`, automatic storage duration; C++ `Sema::ownedExtends`), each
  temporary its reference members and those of its subobjects bind, recursively, a `TExpr.extend`; [class.temporary]/6's
  first exception is about reference parameters, not reference members of parameters. The analysis of an expression
  returns no `Env`, so a const object among them is marked in the tree (`TExpr.constObj` around its `extend`,
  `Env.extendsInTree`, C++ `extendsInTree`) and their IDs are replaced at the end of translation by fresh ones from
  `Env.nextTemp` (`numberExtends` in `Elab.finish`, `TExpr.numberExt`: every `extend` below an argument of a call or
  a throw-expression's operand); the C++ tool draws them from its counter where the walk runs. The machine: `initParams`
  empties `State.extended` around each parameter's initialization and gives the parameter what it collected, just
  after it among the full-expression's temporaries (`temps`) or, for a parameter destroyed when its function exits,
  in `State.ownedBy` (C++ `ownedBy`) by its allocation, ended by `endParams` (in `call`, `inheritInto`) in the reverse
  order of construction, each before its temporaries; an exception leaving a parameter's initialization destroys the
  temporaries it extended; `.throwE` gives the exception object's to it in `State.ownedBy`, destroyed just after it at its
  last point of potential destruction in `handle` (kept by a rethrow, destroyed when an exception leaves the
  initialization, never at `std::terminate`). The policy entry of [expr.call]/7 (`ParamEnd.itanium`, `paramAtEnd`, C++
  `paramAtEnd`): a parameter of a class with a reference member, of its own or of a subobject (`hasRefMember`), is
  destroyed at the end of the full-expression too, as Clang and GCC observably destroy its temporary (`fh1` for
  `h(f(T0{M{1}}))`; the old entry would give `f1h`); only a read of such a parameter through a pointer after its function
  returned tells the difference, and no program does (the snapshot of both tools is unchanged on every program but the
  two this step lifts). Both ends were checked by hand with the new clause disabled. [I] (MODEL 14) the extended
  temporary is destroyed just after its parameter, so before a temporary created after it in the parameter's
  initialization; [I] it is allocated as an automatic one ([basic.stc.general]/2 is silent). Constant evaluation is
  unchanged (calls and throw-expressions are not constant; `reachedExtends` enters neither). No event, read or schema
  field: every log is unchanged but those of the two `later-` programs this step lifts (now
  `temp-extend-aggregate-parameter.cpp`, `temp-extend-aggregate-exception-object.cpp`), which ran. No bug of earlier steps
  was found. `Formal/ParamExt.lean` (`extendRoots_isFound`, `extendRoots_found_ne`, `extendNil`, `extendObject_nil`,
  `ownedExtends_nil`, `ownedExtends_other`, `ownedExtends_plain`, `paramValue_nil`, `paramValue_other`,
  `paramAtEnd_old`, `paramAtEnd_no_ref`, `paramAtEnd_not_class`, `numberExt_owned`, `numberExt_declared`,
  `numberExt_call`, `numberExt_throw`) proves the cheap properties; `Formal/RefTemp.lean`'s `extendRoots_old` restated
  for the declarations' walk. Catalogue: `exception-object-reference-member-temporary` (Clang and GCC destroy the
  temporary before the handler, 5 probes), `parameter-reference-member-temporary-order` (Clang and GCC, 2 probes).
- Constant conversions between pointers to base and derived classes, and S45's leftovers (S46, MODEL.md 9.2 and 14,
  DESIGN.md component 1 and step 5). Constant evaluation converts ([conv.ptr]/3, [expr.static.cast]/10, /2): `constPtr` of
  `TExpr.upcast` (`Consts.upcast`, `upcastPath`: each base-specifier appended, through a virtual base class to its
  subobject in the most derived object, `Layouts.canon`, as the machine's `stepTo`), of `TExpr.downcast` and
  `TExpr.downcastRef` (`Consts.downcast`: the path ends with the base-specifiers and drops them), and `constPath` of
  `TExpr.base` through a virtual base class (before, none); the null pointer value to the null pointer value; a pointer
  past the end or to an object of another class, and a downcast of a pointer to no such base class subobject, undefined
  (`NotConstant.upcast`, `.downcast`, messages naming the rules). [I] A conversion to a virtual base class is a core
  constant expression ([expr.const.core]/2 lists none, /9 keeps the object within its lifetime; the most derived object
  is known). `constInit` is unchanged and accepts what `constPtr` finds, so `B* p = &d;`, `const B& r = d;`, `B* S::p =
  &S::s;` (S21's [I]), `B* q = static_cast<B*>(&d) + 0;`, `A* p = &d;` for a virtual base, `int* q = &d.a;` through one
  and downcasts of static objects' addresses are constant initialization, and constexpr pointers and usable references
  of these forms are usable in constant expressions; `dynamic_cast` stays outside (`later-dyncast-constexpr.cpp`).
  The machine performs the constant initializations without the run-time checks of construction states and records of
  the dynamic type (`State.constPhase`, C++ `constPhase`; [expr.const.core]/9's "specific instance"). [I] [class.cdtor]/1's
  first example (`A* pa = &bobj;` before `bobj`'s construction) is constant initialization, not undefined (candidate
  Core issue). A pointer past the end of an object converted to a base class is undefined in the machine too (before, a
  limit; `ub-base-past-end.cpp`). The policy's second choice of [expr.call]/7, `ParamEnd.atExit` (`--param-end
  itanium|exit` of both tools): every parameter destroyed when its function exits (`paramAtEnd` false), the temporaries
  its reference members bind just after it; `run.py` checks `// expect param-end exit:` (and `... rtl:`) lines against
  the reference, `agreement.sh` compares both tools under it on `param-end-*.cpp`, `temp-extend-aggregate-parameter*.cpp`
  and the programs with that line. [I] An exception that ends a call gives each parameter destroyed when its function
  exits back to the full-expression where its initialization completed (`State.paramPos`, `unwindParams`), so stack
  unwinding destroys every object in the reverse order of the completion of their construction ([except.ctor]/2;
  candidate Core issue against "when the function exits"). Bugs of earlier steps found and fixed, in both tools: `const
  B& r = d;` and `int* q = &d.m;` at namespace scope for a `d` with a user-provided constructor were called undefined
  ([class.cdtor]/1, the machine checking the constant initialization's construction states, since S19); `B* p = &d;`,
  `B* S::p = &S::s;` and the other forms above were dynamic initialization (S21's [I]); `endParams` ended a parameter's
  lifetime without its destructor and destroyed a parameter before a later argument's temporary on an exception (both
  unreachable under the default choice). Every earlier outcome, message and log is unchanged but those of
  `later-temp-extend-downcast-constexpr.cpp` (now `temp-extend-downcast-constexpr.cpp`, running) and
  `limit-base-past-end.cpp` (now `ub-base-past-end.cpp`); no event, read or schema field. `Formal/ParamExt.lean`: the
  owner's walk does not depend on `Env.extendsInTree` (`unmark`, `Env.sameBut`, `extendRoots_mark`, `extendMark`,
  `extendObject_mark`, `ownedExtends_temps`, `bindsTemp_owned`, `ownedExtends_old`, `paramValue_old`: every argument
  conversion accepted before S45 elaborates to the same tree), `paramAtEnd_atExit`, `paramAtEnd_default`, S45's three
  restated for `itanium`; `Formal/BaseConst.lean` (`upcast_null`, `downcast_null`, `constPtr_upcast`, `constPtr_downcast`,
  `constPtr_downcastRef`, `upcastPath_nil`, `upcastPath_step`, `upcastPath_noVirtual`, `upcast_target`,
  `upcast_past_end`, `upcast_other_type`, `downcast_not_suffix`, `ptrTo_single`, `downcast_upcast`). Catalogue:
  `constexpr-virtual-base-conversion-through-subobject`, `constexpr-downcast-wrong-object`,
  `constexpr-base-conversion-past-the-end` (GCC), `constexpr-dynamic-cast-pointer-static-object` (Clang; candidate Core
  issue), probe 3 of `constexpr-pointer-base-subobject-order`, probe 5 of `constexpr-reference-class-temporary`.
- [dcl.ambig.res] by the tracked draft (S47, MODEL.md 9.2 and 14, DESIGN.md step 5). `sizeof ( nofun-type-id )` and
  `alignof ( nofun-type-id )` ([expr.unary.general]/1; CWG2228): [dcl.name]/1 puts parameters-and-qualifiers of a
  nofun-declarator only after a noptr-nofun-declarator, so `T()`, `T(void)`, `T(int)` are no nofun-type-ids and
  `sizeof(X())` is the size of a value-initialized `X`, an unevaluated operand not materialized (S34's reading reversed);
  both parsers recognize declarators by purely syntactic shapes (`ptrShapes`, `noptrShapes`, `suffixShapes`,
  `clauseShapes`, `paramShapes`, `declSpecShape`; names only as type names or not, [stmt.ambig]/3), with
  `nofunTypeIdFollows` (a nofun-type-id with a parenthesized declarator: stops) and `funTypeIdFollows` (no
  nofun-type-id) after `sizeof (`, `alignof (` (`alignof(X())` ill-formed with [expr.alignof]/1 in the message), a cast's
  `(` ([expr.cast]/2: `(int())+1` an addition by the grammar) and `typeid (` (their disjunction: `typeid(T())` unchanged,
  `typeid(X(M(1)))` an expression). [dcl.ambig.res]/1 after a declarator's `(`: `couldBeParams` (startsParams's first
  token, no braced cast, and a reading of a parameter-declaration-clause and its `)`, /3 and /1's trailing-return-type
  sentence included) replaces `startsParams` at every use: false gives `( expression-list )` at namespace and block
  scope, for block statics, later declarators and for-init-statements (`Q q(M(1));`, `Q r(M(4), 0);`, `S a(B()->C);`),
  and in a member-declaration [class.mem.general]/1's error (`memberParenInit`); in `params` redundant parentheses around
  a parameter's declarator-id and ptr-operators (`int(a)`, `M((m))`, `int(*p)`, `int(&r)`; [dcl.fct]/3,
  `parenDeclarator`) declare it as without them, with the same events. A folded block static's pointer into a virtual
  base class subobject runs (`glvAt` through `vbaseSteps`, `baseChain`: `TExpr.base` along base-specifiers, as
  `constPath` reads it). No event, read or schema field. Bugs of earlier steps found and fixed, in both tools: S34's
  `sizeof(X())` (ill-formed for a well-formed program); `sizeof(int(C::*))`, `typeid(int(C::*))`, `alignof(int(*)())`,
  `((int(&)[2])a)` and `using F = int();` were called ill-formed (they stop now). Every earlier outcome, message and
  log is unchanged but `lookup-vexing-parse-param.cpp`'s (`int x(int(a));`, a stop, now runs) and the catalogue probe
  of `sizeof-function-type`. `Formal/AmbigRes.lean` (`fnTypeIdFollows_split`, `nofunTypeIdFollows_unit`,
  `nofunTypeIdFollows_void`, `noptrShapes_nofun_ptrfn`, `couldBeParams_starts`, `couldBeParams_braceCast`,
  `couldBeParams_close`, `couldBeParams_void`, `couldBeParams_named`, `couldBeParams_trailing` and their lemmas) and
  `Formal/FoldVirtual.lean` (`glvAt_old`) prove the cheap properties. Catalogue: `sizeof-function-type` (rewritten,
  Clang and GCC, 4 probes), `sizeof-function-type-accepted`, `alignof-function-type`,
  `sizeof-trailing-return-type-expression`, `object-declaration-trailing-return-type` (GCC), `alignof-expression`,
  `cstyle-cast-value-initialization` (Clang and GCC).
- Temporaries of class type within constant expressions, and `constInit`'s monotonicity (S48, MODEL.md 9.2, DESIGN.md
  step 5). The temporary materialization conversion of a class prvalue no reference extends (`TExpr.temp (.classT c)
  v`, a const object or not) creates an object whose lifetime begins within the evaluation ([expr.const.core]/2) and
  ends at the end of the full-expression ([class.temporary]/4): `constPath` gives it a root of its own, `CRoot.temp ty
  vals` (C++ `RootK::Temp`, the TK::Temp node, its values computed when read), whose values `tempVals`/`tempValsL` (in
  the evaluators' mutual block, structural) take from the prvalue's initialization: `build` with brace elision,
  designators, aggregate bases and constant default member initializers, `zero`, a copy of a constant object or of
  another such temporary (`Consts.copyOf`), a prvalue conditional's selected operand, a comma's right operand; read by
  `constCell` (`constRead`, `cellWhy`: a non-active union member `inactive`). Not constant: a user-provided constructor
  (`call`, as before), a temporary whose destruction invokes a non-constexpr function (a user-provided destructor, or a
  base's or non-variant member's, [class.dtor]/9, /13; `Consts.userDtors`, kept across `Env.after`; `whyNot` gives
  `call` after the initialization's rule), undefined operations. [I] Two such temporaries are two objects whatever their
  values ([intro.object]/9; `cmpPtr`, `CPtr.diff`, C++ `sameRoot`); [I] a temporary with a scalar of pointer type, or a
  bit-field read, stops (`CScalar`); [I] a constant initializer's pointer into one after its full-expression
  (`NotConstant.tempResult`, CWG1634: the temporary's storage duration is unspecified) stops, and `constInit` never
  accepts it. Where a constant expression is required and the expression has a class temporary `whyNot` cannot judge,
  `Env.constStop` (C++ `constStop`) stops instead of calling it ill-formed (enumerators, bit-field widths, case labels,
  narrowing, static data members' in-class initializers, `Env.classify`). The pure block `constInit`...`whyNotL`,
  `Env.userFn` and `Env.notUsable` moved before `narrowing` in Elab.lean (no change). No event, read or schema field:
  every log and every earlier outcome and message is unchanged but `later-cast-ref-temp-class-constant.cpp`'s (now
  `cast-ref-temp-class-constant.cpp`, running). Bugs of earlier steps found and fixed, in both tools, present since class
  prvalues' member access and these contexts entered the subset (before S1): `enum E { a = S{5}.v };`, `int b :
  S{3}.w;` and `case S{1}.w:` called ill-formed; `char c{S{1}.w};` called narrowing; `int x = S{5}.v;` at namespace
  scope dynamic initialization (a `y = f()` defined earlier that reads `x` returned 0; Clang and GCC return 5); and, since
  S40, a copy by a trivial copy constructor of a constexpr object at namespace scope (`M m = cm;`) was dynamic
  initialization, now constant (`constInit` through `Consts.copyOf`, also for `M n = N{{3, 4}, 5}.m;`;
  `constexpr-class-copy-order.cpp`).
  `Formal/ConstMono.lean` (S47's open item): `mono_all` (S45's four evaluators, copied as `S45.*` from `5deac27`: where
  one gives a value today's gives the same, by mutual functional induction, `S45.constEval.mutual_induct`, whose motives
  are ordered constEval, constMemPtr, constPtr, constPath), `constAddr_static`, `addr_mono`, `constInit_mono`; it holds
  for S48's evaluators unchanged. `Formal/ClassTemp.lean` (`constPath_temp`, `constPath_constObj_temp`,
  `constPath_temp_userDtor`, `tempValsL_lit`, `tempVals_build_lit`, `constRead_temp`, `constRead_temp_member`,
  `cmpPtr_temp_ne_eq`, `diff_temp`, `staticPtr_temp`, `constInit_addr_temp`, `whyNot_temp_userDtor`);
  `Formal/ConstValue.lean`'s `diff_add` restated for pointers into objects that are not such temporaries. Catalogue: probe 2
  of `constexpr-value-initialization-dmi` (GCC rejects `S().v` with a default member initializer).
- Bit-fields in constant evaluation, class prvalue conditionals and commas as constant initializers, and pointer scalars
  of temporaries (S49, MODEL.md 9.2 and 14, DESIGN.md step 5). One bit-field store value: `bitValue` (the [I] of MODEL 14,
  [class.bit]/4, [expr.assign]/4, [dcl.init.general]/15.9 in this draft; before cited as /7 and /16) moved from
  `Machine.lean` to `Types.lean` with `Layouts.bitFieldAt` (C++ `Layouts::bitValue`, `Layouts::bitFieldAt`), the
  machine's store calling it, its snapshot unchanged. Constant evaluation keeps an object's values only through `bitVals`
  (a write to a bit-field reduced at its width and type): `Env.storeConst`, `constPath` of a class temporary (C++
  `tempRootVals`), `Env.foldInit`; `constCell` and `cellWhy` read bit-field members (C++ `cellOf`, `constCell`); Clang
  and GCC compute the same values in their constant evaluators. Class prvalue conditionals and commas that initialize an
  object in place ([dcl.init.general]/15.6.1, [expr.cond]/7, [expr.comma]/1): `constInit` (each pointer `staticPtr`),
  `constInitCx` (automatic addresses for automatic variables), `constVals` and `tempValsL` (subobjects of temporaries,
  default member initializers; C++ `inPlaceWrite`) take their values from `tempVals`; `whyNot` names `read` for a
  condition that is not constant and `call` for a user-provided constructor or a discarded left operand whose temporary
  has a user-provided destructor (`S s = (T{1}, S{2});` dynamic). Pointer scalars of temporaries, option (b): `CScalar.ptr`
  of a `CBase` (a root that is not a temporary created within the evaluation; `CBase.root`, `CRoot.base?`); a pointer
  into another such temporary stops, naming the case (`NotConstant.tempPtr`, treated as `unknown` by `Env.constStop`,
  static_assert, constexpr and potentially-constant variables and references; C++ `NotConst::TempPtr`); identity,
  `cmpPtr` and `CPtr.diff` unchanged; `int* q = S{&g}.p;` is constant initialization when the value read is `staticPtr`
  (Clang and GCC agree on the order). No event, read or schema field: every log is unchanged, and the snapshot of both
  tools on every earlier program and probe is unchanged but the three `later-` programs this step lifts (now
  `constexpr-class-temporary-bit-field-member.cpp`, `constexpr-class-prvalue-comma-variable.cpp`,
  `constexpr-class-temporary-pointer-member.cpp`). Bugs of earlier steps found and fixed, in both tools: since S40,
  `enum E { a = s.b };`, `case s.b:` and `int w : s.b;` for a constexpr `s` were called ill-formed, `signed char
  d{s.i};` was called narrowing, `int z = s.b;` at namespace scope was dynamic initialization (an earlier `y = f()` read
  0; Clang and GCC 5), and static_assert, const integer variables and constexpr copies reading bit-fields stopped; since
  S48 `static_assert(S{1, 5}.b == 5)` stopped; since the first commit (`38fa021`) `S s = true ? S{1} : S{2};`, `S t =
  false ? S{3} : S{4};`, `T u = { true ? S{3} : S{4}, 2 };` and a default member initializer `S s = true ? S{1} :
  S{2};` used by `T t;` at namespace scope were dynamic initialization (Clang and GCC: constant); `S t = (S{3}, S{4});`
  was dynamic until S48 and stopped since, as did `constexpr S s = (S{1}, S{2});` and `constexpr S s = c ? S{1} :
  S{2};`. `Formal/BitConst.lean` (`bitValue_moved`, `bitValue_bool`, `bitValue_unsigned`, `bitValue_signed`,
  `constCell_old`, `bitVals_nil`, `bitVals_none`, `constInit_cond`, `constInit_comma`, `scalar_val`, `scalar_ptr_none`)
  proves the cheap properties; `Formal/ClassTemp.lean`'s `constPath_temp`, `constPath_constObj_temp`, `tempValsL_lit`
  restated; `Formal/ConstMono.lean`'s `constInit_mono` holds unchanged. Catalogue: `union-bit-field-narrowing` (GCC).
- `dynamic_cast` and polymorphic `typeid` in constant evaluation, `==`/`!=` on `type_info` (S50, MODEL.md 9.2 and 14,
  DESIGN.md step 5). `constPtr` evaluates `TExpr.dynCast`, `TExpr.dynCastRef` and `TExpr.typeidDyn` (C++ `dynamicC`) where
  the dynamic type is known ([I] `Consts.dynKnown`: an object usable in constant expressions whose values `Consts.vals`
  has, a temporary created within the evaluation, `CRoot.temp`, and their subobjects; no object is under construction
  within a constant evaluation of the subset): `Consts.dynObj` finds the most derived object (`Layouts.latticeRoot` and
  `baseStepAt`, moved from the machine to `Types.lean`) and the canonical path of the subobject in it, checks the
  operand's class ([expr.dynamic.cast]/7, [expr.typeid]/4); `Consts.dynCastPtr` is the machine's `dynCastPtr` without the
  records (null to null, /6; the most derived object for void, /8; S22's `DynCast.cast` on `Consts.dyn`, /9, formed
  through `Layouts.canon`; null on failure, /10), the tables written at each polymorphic class's closing brace by
  `Env.dynClassOf`, the function `Elab.finish` writes `Program.dynClasses` with (C++ reads `prog.dynClasses`, built
  there by `dynTable`); `Consts.typeidPtr` gives `CRoot.typeInfo` of the most derived object's class (C++ `CRoot.ti`). Not
  constant, by `whyNot`, with the rule: a failed cast to a reference type (`NotConstant.badCast`, [expr.const.core]/2's
  exception object bullet; `badCastUnreachable`, its "no definition of the exception type is reachable" bullet, where the
  implementation's `std::bad_cast` is not yet defined, `Consts.badCast`), `typeid(*p)` of the null pointer value
  (`badTypeid`), and a glvalue an id-expression naming a variable not usable in constant expressions designates
  (`dynUnknown`, /2, /9; `constPathVar`); [I] an object not usable reached through a pointer operand or a pointer or
  reference usable in constant expressions is read as constexpr-unknown too (`dynUnknownVia`, candidate Core issues: /2's
  bullet says "on a glvalue", /9 names only objects id-expressions refer to): a stop where a constant expression is
  required (`Env.constStop` with `required`), dynamic initialization otherwise, a reference so initialized potentially
  usable with its uses stopping. `constInit` is unchanged: namespace-scope pointers, references and `type_info`
  references so initialized are constant-initialized; folded block statics write a `type_info` address as `&typeid(T)`
  (`Env.litOfVal`). [type.info]: `TExpr.opCall` of the implementation's `type_info::operator==` (`Consts.typeInfoEq`) on
  two `type_info` objects compares their types (`typeInfoSame`; `!=` is `!(x == y)`), and `Env.callsImpl` no longer stops
  on it; `cmpPtr` keeps `unknown` for `type_info` addresses. No event, read or schema field: every log and every earlier
  outcome and message is unchanged but those of `later-dyncast-constexpr.cpp` (now `dyncast-constexpr-object.cpp`,
  running) and the catalogue probe `constexpr-dynamic-cast-pointer-static-object` (now `.ce.cpp`, its stop naming the
  case). Bugs of earlier steps found and fixed, in both tools: since S22, `const void* v = dynamic_cast<const void*>(pb);`,
  downcasts and cross-casts of a constexpr `pb` into a constexpr object at namespace scope were dynamic initialization (an
  earlier `y = f()` read null), and since S33 `const D& rd = dynamic_cast<const D&>(*pb);` too (`y = f()` reading `&rd` was
  undefined behaviour); since S34, `const std::type_info& r = typeid(*pb);` and `&typeid(d)` for a constexpr `d` were
  dynamic, and every `==`/`!=` on `type_info` in a constant expression and every constexpr `dynamic_cast` or polymorphic
  `typeid` stopped, the ill-formed ones too; since S41 and S46, `constexpr const int* p = a + 1;` and `constexpr const P* p
  = &lq;` at block scope for constexpr automatic `a` and `lq` were called ill-formed (`constInitCx` accepted only `&x` forms
  for automatic storage duration; it accepts every pointer value `constPtr` finds that is not into a temporary created
  within the evaluation now). `Formal/DynConst.lean` (`dynCastPtr_null`, `constPtr_dynCast_null`, `dynCastRefPtr_null`,
  `typeidPtr_null_star`, `typeidPtr_null`, `dynObj_unknown`, `dynCastPtr_unknown`, `typeidPtr_unknown`, `latticeRoot_nil`,
  `dynCastPtr_void_self`, `typeidPtr_self`, `dynClassOf_cls`, `dynTable_added`, `baseStep_moved`, `latticeRoot_moved`,
  `typeInfoSame_refl`, `typeInfoSame_symm`, `typeInfoSame_types`, `constEval_opCall_other`, `callsImpl_none`,
  `constInitCx_ptr`) proves the cheap properties; `Formal/ConstMono.lean`'s `constInit_mono` holds unchanged. Catalogue:
  `constexpr-dynamic-cast-pointer-static-object` (rewritten for the [I]: GCC, a `.ce.cpp` probe),
  `dynamic-cast-pointer-static-object-order` (GCC), `typeid-constexpr-unknown-variable` (Clang and GCC follow /9's example
  `typeid(dc)`, a candidate Core issue, 3 probes), `typeid-constexpr-unknown-variable-converted`,
  `typeid-unknown-object-through-usable-reference` (Clang, 3 probes), probes 3 and 4 of `constexpr-virtual-base` and 5 to 7
  of `constexpr-automatic-reference`.
- constexpr functions declared and called at run time, and the invocation rules of [expr.const.core]/2 (S51, MODEL.md
  9.2 and 14, DESIGN.md component 7 and step 5). Both parsers take `constexpr` on functions where S40 and S41 take it,
  and on a constructor or destructor in its class among its leading `constexpr`, `explicit` and `virtual`
  (`Parse.ctorConstexpr`, C++ `ctorConstexpr`), at namespace and block scope, in linkage-specifications, by qualified
  names, in and outside classes, defaulted and deleted (`FunDef.constexpr`, `MethodDef.constexpr`, `Stmt.funDecl`'s last
  field; C++ `isConstexpr`); a second `constexpr` or `constexpr` with `consteval` ill-formed ([dcl.spec.general]/2),
  `consteval` a stop ("an immediate function is not in the reference yet", `Parse.immediateCheck`). Semantic analysis:
  `FunSig.constexpr`, `MethodInfo.constexpr`, `CtorInfo.constexpr`, `AssignInfo.constexpr`, `ClassInfo.dtorConstexpr`,
  decided by the first declaration; [dcl.constexpr]/1's agreement of every declaration (namespace and block scope, member
  definitions outside the class, `elabMethod`) and implicit inline (`FunSig.inline`, [basic.def.odr]/13 for members too);
  /5's `bar` a redefinition; `Env.literal` counts user-provided constexpr constructors that are not copy constructors
  and user-provided constexpr destructors ([basic.types.general]/9, `literal_mono`). [expr.const.core]/2: `whyNot` takes
  `Env.callWhy` (C++ `callWhy`) for an invocation: `call` for a non-constexpr function, the new
  `NotConstant.undefinedConstexpr` for a constexpr one no definition of which ended before the point ([I] "undefined" at
  the point, in one translation unit, [dcl.constexpr]/1's `small(2)`/`large(4)`; `Env.defined`, free functions added at
  the end of their definitions; a member function defined in its class from the closing brace), ill-formed with the rule;
  `NotConstant.constexprCall` for a defined one, which stops (`Env.constStop` for enumerators, bit-field widths, case
  labels, narrowing, static data members, and variables with static storage duration, which the draft may make constant
  initialization, `Env.classify`; constexpr variables and references; static_assert; potentially-constant variables'
  reads through `Env.unread`); [I] a virtual call is `constexprCall` if any final overrider of its function is constexpr
  (`Env.overriders`). User-provided constexpr destructors: `Consts.cxDtors` (C++ `cxDtors`), beside `Consts.userDtors`,
  for temporaries' destruction and constant destruction (a stop). The machine is unchanged. No event, read or schema
  field: every log of a program without a constexpr function is unchanged, and the snapshot of both tools on every
  earlier program and probe differs only on the 6 `later-` programs with constexpr functions (three now run, renamed
  `constexpr-fn-call.cpp`, `-block-declaration`, `-member`; `later-constexpr-constructor.cpp` and
  `later-static-assert-message-expression.cpp` stop later; `later-consteval.cpp`'s message) and 16 catalogue `.ce.cpp`
  probes, which still stop, at the call. Bugs of earlier steps found and fixed: `explicit constexpr S(int)` was called
  ill-formed by both tools (S40), and the C++ tool called an in-class `const S operator=(const S&) { ... }` ill-formed
  (S39). Design (DESIGN.md component 7, [D]): the constant evaluation of calls is the machine's constant mode, run by
  semantic analysis at the point, the pure evaluators kept for what they decide today; the depth and step limits policy
  entries. `Formal/ConstexprFn.lean` (`ctorConstexpr_zero`, `ctorConstexpr_plain`, `immediateCheck_plain`,
  `whyNot_mcall`, `whyNot_ctor`, `callWhy_not_constexpr`, `callWhy_virtual_not_constexpr`, `callWhy_none`,
  `callWhy_undefined`, `callWhy_defined`, `constexprCall_stops`, `literal_mono` against S50's `Env.literal`,
  `redeclared_constexpr`) proves the cheap properties; `Formal/ConstexprVar.lean`'s `whyNot_call` restated
  (`= callWhy f false`), `Formal/ClassTemp.lean`'s `constPath_temp` with `Consts.cxDtors`; `Formal/ConstMono.lean`'s
  `constInit_mono` holds unchanged. Catalogue: probes 4 and 5 of `duplicate-constexpr-specifier` (Clang).
- The constant evaluation of calls of constexpr functions, slice 1: the machine's constant mode over scalars (S52,
  MODEL.md 9.1, 9.2 and 14, DESIGN.md components 1 and 7, "Termination", step 5). Semantic analysis reaches the machine
  through a hook (`Env.constHook`, typed by `Elab.ConstQuery`, set by `translateWithLog` to `Eval.constEvalCall` in
  `formal/Cxx/Eval/Const.lean`; C++ `lang::constEvalCall`, `lang::ConstQuery` in `lang.h`, `Sema::Query`; `NotConst`
  moved to `lang.h`), with the program's snapshot at the point (`Env.snapshot`: `Env.bodies`, the definitions that have
  ended, and `Env.methods`; C++ `prog` as built, definitions through `Machine::defn`). The constant mode (`State.cmode`,
  `cexprs`, `outside`; C++ `Machine::cq`, `cexprs`, `outside`) reads `unset` orders as written ([intro.execution]/16),
  makes the objects whose lifetime did not begin within the evaluation allocations on demand (`outsideVar`: from
  `Consts.vals` if usable in constant expressions, else without values), and checks [expr.const.core]/2 where the machine
  meets it: block statics not usable (`staticInit`, `NotConstant.staticVar`), invocations by `Env.callWhy` (`constInvoke`),
  the depth of constexpr invocations and the full-expressions evaluated (`call`, `fullExprD`; `NotConstant.limit`), the
  machine's undefined and erroneous operations (`stopWhy`, `NotConstant.operation`), the floating-point bullet (`fneg`,
  `farith`), reads of objects not usable (`checkConstRead`), modifications of outside objects (`writeAt`), throws
  (`constThrow`); its own limits and internal stops are stops (`NotConstant.notYet`). The boundary: integer, bool,
  enumeration and floating results (`resultVal`); pointer and reference parameters and results, class objects created
  within the evaluation or read from outside, class results, member calls and handlers stop, naming the slice. Policy
  entries `constexprDepth` (512) and `constexprSteps` (1,048,576) ([implimits]; `--constexpr-depth N`, `--constexpr-steps
  N` of both tools; `run.py` checks `// expect constexpr-depth N:` and `// expect constexpr-steps N:`, `agreement.sh`
  compares both tools under them). Semantic analysis: `Env.constValue` and `Env.constInt` (today's evaluators first, the
  constant mode only where `whyNot` names `constexprCall`), at static_assert (`Env.assertVerdict`), enumerators, bit-field
  widths, case labels, narrowing and `Env.constStop` (a rule ill-formed where a constant expression is required, with the
  rule in the message), and `elabVar`'s folding (`Env.foldStep`, `Env.foldCalls`; C++ `foldCalls`) of the initializers of
  constexpr, potentially-constant and static-storage variables into the literals of their values, so constant
  initialization ([basic.start.static]/2), `Env.storeConst` and the machine's constant phase never invoke a function; a
  rule makes a constexpr variable ill-formed, a potentially-constant one not usable, a static one dynamically initialized.
  `Env.keepStatics` keeps a body's block statics in `Env.consts` for later evaluations. The ten scalar
  `later-constexpr-fn-*` programs run as `constexpr-fn-*.cpp` (`-static-member` as `constexpr-fn-static-member-init.cpp`);
  the other `later-constexpr-*` programs and the catalogue's `.ce.cpp` probes keep stopping, 11 of them at a narrower stop
  of the constant mode. No event, read or schema field: every earlier outcome, message, layout and log is unchanged but
  those of programs whose constant expressions or constant initializers call constexpr functions. No bug of earlier steps
  was found. `Formal/ConstMode.lean` (`constValue_constEval`, `constValue_constPtr`, `constValue_constMemPtr`,
  `constValue_not_call`, `constInt_constEval`, `assertVerdict_old`, `foldStep_old`, `foldCalls_old`, `constCall_default`,
  `resultVal_int`, `resultVal_ptr`, `resultVal_memPtr`, `resultVal_obj`, `stopWhy_undefined`, `stopWhy_erroneous`,
  `stopWhy_limit`, `stopWhy_internal`, `stopWhy_notYet`, `unsequenced_unset_const`, `inOrder_unset_const`,
  `inOrder_unset_run`, `policy_constexprDepth`, `policy_constexprSteps`) proves the cheap properties;
  `Formal/ConstMono.lean`'s `constInit_mono` holds unchanged. Catalogue: probe 5 of `float-overflow-constant` (Clang).
- The constant evaluation of calls of constexpr functions, slice 2: pointers, references and class objects without
  constructors (S53, MODEL.md 9.1, 9.2 and 14, DESIGN.md component 7 and step 5). Parameters and results of pointer,
  reference and pointer to member type are passed as the machine passes them (`constInvoke`; a reference parameter binding
  the temporary its argument materializes, [dcl.init.ref]/5, [class.temporary]/6); objects whose lifetime did not begin
  within the evaluation are allocations of any type (`outsideVarF`, C++ the same, `State.outside` of `OutsideObj` with its
  static storage duration): a usable one's cells by `Consts.vals`' paths (`outsideCells`, unions by the last write's member,
  `activeCells`), its pointer and member pointer values converted by `valOfC` (`Ptr.ofC`; roots made outside objects in
  turn, registered first; `CRoot.str` a string literal object of the evaluation, `constStr`; `CRoot.typeInfo` and dynamic
  classes, `hasDynamic`, stop); objects of class type created within the evaluation are allocations (`alloc` no longer
  stops), checked where the machine meets what would invoke a function: `ctorInto`, `inheritInto`, `inheritedInto`, a
  `.setDynamic` step, a destructor that is not trivial in `destroyAll` and C++ `full` (`ConstMode.nontrivialDtor`,
  `ConstQuery.nontrivialDtor`), each a stop of slice 3; so aggregate initialization, value- and zero-initialization,
  implicitly defined default constructors performed in place and trivial copies and assignments run. The comparison
  bullet: `ptrCmp` gives [expr.eq]/4.1 as the draft does (bug fixed below); each evaluation of a string-literal in the
  constant mode is its own object (`State.cstrs`, `ConstStr`), and an equality comparison of two that could be one object
  is [expr.const.core]/2's bullet on potentially non-unique objects (`nonUnique`, `couldOverlap`, `NotConstant.nonUnique`;
  [D] `p == p` determinate, the draft's `b3`; [I] a string value from outside, whose evaluation `Consts` does not record,
  stops where it matters, and so do two of different element types). The boundary (`resultVal s`, `resultPtr`, `resultAt`;
  C++ `Machine::resultPtr` over `lang::ConstScalar`, which `Sema::toScalar`/`ofScalar` convert): pointers into outside
  objects and string literal objects as `CPtr.elem` of their roots, member pointers as they are, a pointer into an object
  created within the evaluation `NotConstant.localResult` ([expr.const.init]/2, /3; [I] this draft has no invalid pointer
  value for it, [basic.compound]/6, so [expr.const.const]/4 does not apply), `tempResult` into a temporary, a stop into a
  temporary a reference extends; [D] glvalue results cross as the pointer `.addr` gives; [I] a dangling pointer's
  comparison (implementation-defined, [basic.compound]/6) compares it as a pointer to its object. Semantic analysis enters
  the constant mode where `whyNot` names `constexprCall` or `tempPtr` (`NotConstant.machine`, C++ `machineCase`), folds
  pointer results (`Env.litOfVal`, now also into string literal objects, [I] the run-time policy's shared object) and
  reference initializers (`elabVar`'s reference path, C++ `var`), so namespace-scope pointers and references initialized
  by calls are constant-initialized ([basic.start.static]/2). No event, read or schema field: every earlier outcome,
  message, layout and log is unchanged but those of the five `later-` programs lifted (`constexpr-fn-pointer-parameter.cpp`,
  `-reference-parameter`, `-pointer-result`, `-class-object-read`, `constexpr-class-temporary-pointer-into-temporary.cpp`),
  two `later-` programs and four catalogue probes whose stops narrowed, and two catalogue probes that now get the outcome
  their entries claim (`const-object-trivial-assignment-constant` ill-formed, `const-aggregate-initialization-modification-constant`
  running). Bugs of earlier steps found and fixed, in both tools: the machine called every past-the-end pointer compared
  with a pointer into another object unspecified, also at run time, where [expr.eq]/4 makes `a + 2 == b + 1` unequal
  (since the first commit); unary `+` on a pointer was called ill-formed ([expr.unary.op]/7; `+"foo"`, `+a`). Found, not
  fixed (Next): a call's reference result designating an object whose lifetime ended is an indirection in the machine,
  undefined, where [dcl.ref]/6's note allows binding a reference to it. `Formal/ConstPtr.lean` (`resultPtr_outside`,
  `resultPtr_ofC`, `resultPtr_str`, `resultPtr_created`, `resultVal_created`, `alloc_old`, `foldl_noUnion`,
  `outsideCells_scalar`, `couldOverlap_self`, `couldOverlap_nil`, `couldOverlap_diff`, `machine_iff`) proves the cheap
  properties; `Formal/ConstMode.lean`'s `constValue_not_call`, `assertVerdict_old`, `unfolded` (so `foldStep_old`,
  `foldCalls_old`), `resultVal_int`, `resultVal_memPtr`, `resultVal_obj` restated, `resultVal_null` new, `resultVal_ptr`
  dropped; `Formal/Construction.lean`'s `inheritInto_params_first` restated for the constant mode's check;
  `Formal/ConstMono.lean`'s `constInit_mono` holds unchanged. Catalogue: `string-literal-nonunique-comparison-constant`
  (GCC, 2 probes), `past-the-end-complete-object-comparison-constant` (GCC).
- S53's leftovers (S54, MODEL.md 9.1, 9.2 and 14, DESIGN.md component 7 and step 5). The typed tree tells the draft's
  indirection (`TExpr.deref`: unary `*`, subscripts, `->`, `->*`, `*this`, `typeid(*p)`'s object) from the glvalue a
  reference designates (`TExpr.refGlv`, C++ `TK::RefGlv`: variables, static and reference members of reference type,
  calls returning lvalue references, the reference parameter of implicit copy functions, `dynamic_cast` and `static_cast`
  to reference types), committed first with every snapshot unchanged; the machine checks an indirection's storage
  (`derefPtr`; [basic.compound]/6) and a reference's glvalue nothing (`refLoc`; [dcl.ref]/6's note), the accesses checking
  the object with their messages ([basic.life]/7, /8). [I] (candidate Core issue) binding, naming, returning and passing on
  a reference to an object whose storage has ended is defined, only an access undefined (the draft is silent once the
  storage is released). `Alloc.live` is the storage, the lifetime the construction states', union members' and the
  policy's. Policy consequence ([expr.call]/7): a reference to a by-value class parameter with a destructor that is not
  trivial, returned and read in the full-expression, reads it under `--param-end itanium`, undefined under `exit`
  (`param-reference-result-class.cpp`). References to extended temporaries from calls: `Env.foldExtends` (C++
  `foldExtends`) folds each extended temporary's initializer that the constant evaluation reaches, scalars to literals and
  aggregates one scalar at a time (`Env.foldValue`, S52's `foldStep`), first in `Env.foldStep` (an `extend`'s address is
  constant whatever its initializer), the `extend` keeping its ID, storage duration and type, so `const int& r = f();` is
  judged as `const int& r = 4;` ([D]); `resultAt`: into a temporary a body's reference extends `localResult`, into the
  expression's own still-live one a narrowed stop. String literal identities: `CRoot.str`, `CBase.str` and `TExpr.strLit`
  carry the evaluation of the string-literal (`Option Nat`; `Env.identify`, `Env.nextStr` at `Env.storeConst`; C++
  `keepConst`, `TK::StrLit`'s value, `ConstScalar::strEv`), the pure `cmpPtr` compares one identity as one object and two by
  `couldOverlap` (`PtrOrd.nonUnique`), now `Elab.lean`'s (C++ `couldOverlapUnits` in `lang.h`) and shared with the
  machine's `nonUnique`, which makes one allocation per identity (`constStr`, `ConstStr.ev`); S41's and S53's [I]s on string
  literal comparisons lifted. Automatic addresses through calls tested (S53's machinery). No event, read or schema field.
  Bugs of earlier steps found and fixed, in both tools: a dangling reference result was called undefined where nothing
  accessed it (also in the constant mode); `"foo" - "foo"` was constant 0 (two evaluations taken for one array, [expr.add]/5);
  move-eligible operands of return statements were lvalues ([expr.prim.id.unqual]/15: `int& f() { int x; return x; }` and
  `S f() { S s; return s; }` with `S(S&)` were accepted; `moveEligible`, `bindRefOf`'s xvalue case asking `boundTemp`;
  `ub-dangling-local.cpp` rewritten to return through a reference local); two operands of array type to `==`, `!=`, `<`,
  `>`, `<=`, `>=` were converted to pointers ([expr.eq]/1, /2, [expr.rel]/1, /2: ill-formed). Every earlier outcome,
  message, layout and log is unchanged but those of the two `later-` programs lifted
  (`constexpr-fn-reference-temporary-result.cpp`, `constexpr-fn-string-literal-outside-compare.cpp`) and of
  `ub-dangling-local.cpp` (ill-formed as it was written). `Formal/RefGlv.lean` (`derefPtr_refLoc`, `derefPtr_live`,
  `refLoc_state`, `refLoc_dead`, `evalL_refGlv`, `evalL_deref`), `Formal/FoldExtend.lean` (`foldExtends_extend`,
  `foldExtends_var`, `_lit`, `_call`, `_zero`, `resultAt_extend_dead`), `Formal/StrIdentity.lean` (`cmpPtr_str_self`,
  `cmpPtr_str_fresh_overlap`, `_apart`, `nonUnique_overlap`, `_apart`, `diff_fresh`, `identifyStep_fresh`, `_other`,
  `constStr_reuse`), `Formal/MoveEligible.lean` (`moveEligible_auto`, `_static`, `_expr`) prove the cheap properties;
  `Formal/ConstMode.lean`'s `unfolded`, `foldStep_old`, `Formal/ConstValue.lean`'s `diff_add`, `constPath_reference`,
  `Formal/AggRef.lean`'s and `Formal/ParamExt.lean`'s cast forms restated; `Formal/ConstMono.lean`'s `constInit_mono` holds,
  its S45 copy reading `refGlv` as the `deref` it replaces. Catalogue: `constexpr-indirection-dangling-pointer` (Clang and
  GCC), `return-parameter-reference-null`, `string-literal-nonunique-subtraction-constant`, `string-literal-array-comparison`
  (GCC), probes 3 to 6 of `string-literal-nonunique-comparison-constant`, 8 to 10 of `constexpr-automatic-reference`, 6 of
  `constexpr-reference-class-temporary`.
- The constant evaluation of calls of constexpr functions, slice 3a: constexpr constructors and destructors without records
  of the dynamic type, class results, constant destruction (S55, MODEL.md 9.1, 9.2 and 14, DESIGN.md component 7 and step
  5). The snapshot carries the plans of destruction of the classes complete at the point (`Env.dtorPlanOf`, `Env.dtorPlans`,
  `Env.nontrivialCtors`, which `Elab.finish` produces the program's with; C++ `Sema::dtorPlanOf` at each closing brace) and
  the policy's points of destruction of parameters (`Sequencing.paramEndsOf`, `withParamEnds`; C++ `ConstQuery::paramAtEnd`),
  so a parameter the constant mode creates ends as at run time under either `--param-end` choice ([dcl.constexpr]/4,
  [expr.call]/7). S53's stops at constructors and destructors are the steps: `ctorInto`, `inheritInto`, `inheritedInto` and
  `destroyObj` run the constructor's list and body and the destructor's plan in the constant mode, the invocation checked
  first (`constCtor`, `constDtor`: `Env.callWhy` through `Env.constCallWhy`, the implementation's library a stop, implicitly
  defined and defaulted ones constexpr), counted in the depth, with the construction states and the checks of
  [class.cdtor]/1, /3, [class.base.init]/18 as at run time (`State.constPhase` only at the program's start); an object of a
  polymorphic class or of a class with a virtual base class keeps its stop (`dynSlice`). `ConstMode.nontrivialDtor` is gone.
  Class results: `constInvoke` no longer stops on one; a class initialization crosses the boundary as its constituent
  values by their paths (`Env.constObjHook`, `Eval.constEvalObj`, `objVals`, `resultValIn`; C++ `lang::constEvalObj`,
  `ConstObjVal`), its result object the variable's or extended temporary's (`State.cresult`, begun unconstructed for a
  constructor), an erroneous constituent value [expr.const.const]/4's `NotConstant.erroneousResult`; the initializations of
  constexpr, potentially-constant and static-storage variables (default-initializations included), aggregate members and
  extended temporaries fold to `TExpr.build` of literals (`Env.foldObject`), so constant initialization invokes nothing and
  namespace-scope objects initialized by constexpr constructors or class results are constant-initialized
  ([basic.start.static]/2); `Env.constStopInit` (C++ `constStopInit`) lets a rule leave a dynamic initialization of a class
  object. Constant destruction ([dcl.constexpr]/6, [expr.const.defns]/3): the hypothetical destruction of a constexpr
  variable or of a constexpr reference's temporary whose destruction invokes a user-provided constexpr destructor is
  evaluated (`Env.constDtorHook`, `Eval.constEvalDestroy`), a rule ill-formed; such an object with static storage duration
  is destroyed after every other one at termination ([basic.start.term]/3, `Program.constDestruction`). No event, read or
  schema field. Every earlier outcome, message, layout and log is unchanged but those of the seven `later-` programs lifted
  (now `constexpr-constructor.cpp`, `constexpr-fn-user-constructor-local.cpp`, `-nontrivial-destructor-local`,
  `-temporary-destructor`, `-class-result`, `-constant-destruction`, `constexpr-fn-inherited-constructor-variable.cpp`), the seven non-polymorphic
  [class.cdtor] catalogue probes, now ill-formed as their entries claim (`cdtor-before-construction-constant` 1 to 4,
  `cdtor-own-initializer-constant` 1 and 2, `cdtor-after-destruction-constant`), and seven probes whose stops narrowed (the polymorphic and member-call `.ce.cpp` ones). No
  bug of earlier steps was found. `Formal/ConstCtor.lean` (`snapshot_dtors`, `snapshot_nontrivialCtors`, `dtorPlans_cls`,
  `paramEndsOf_funs`, `paramEndsOf_not_class`, `paramEndsOf_atExit`, `constCtor_ref`, `constDtor_ref`, `constCtor_call`,
  `constCtor_undefined`, `ctorInto_checks_first`, `resultValIn_none`, `resultValIn_int`, `resultValIn_memPtr`,
  `objVals_none`, `objVals_some`, `foldObject_build`) proves the cheap properties; `Formal/Construction.lean`'s
  `inheritInto_params_first` restated for `constCtor`; `Formal/ConstMono.lean`'s `constInit_mono` holds unchanged.
  Catalogue: `constexpr-parameter-destruction-point` (Clang), probe 7 of `constexpr-reference-class-temporary` (GCC).
- The constant evaluation of calls of constexpr functions, slice 3b: polymorphic objects, records of the dynamic type,
  `dynamic_cast` and `typeid`, member and virtual calls (S56, MODEL.md 9.1, 9.2 and 14, DESIGN.md component 7 and step 5). The
  snapshot carries the tables of final overriders and of base class subobjects of the classes complete at the point
  (`Env.vtables`, `Env.dynTables`, which `Elab.finish` produces the program's with; C++ `Sema::vtableOf` beside `dynTable` at
  each closing brace), committed first with every snapshot unchanged. `dynSlice` and its stops are gone: the constructors'
  `.setDynamic` steps and the plans' `dynamic` steps set the records of objects created within the evaluation, in
  complete-object and base-subobject modes (`TFun.vinits`, `TExpr.asBase`, `DtorPlan.vparts`), and class results cross the
  boundary as their constituent values without the records (`objVals` with `nv`, the places of virtual base classes skipped,
  a most derived object's virtual base class subobjects by their indices), the folded form adding the `.setDynamic` steps a
  completed construction leaves (`Env.foldRecords`, `Layouts.dynObjs`, `Layouts.ownersComplete`; C++ `Layouts::dynObjs`,
  `ownersOf`, `dynInUnion`), so namespace-scope objects of such classes are constant-initialized ([basic.start.static]/2,
  `constexpr-polymorphic-order.cpp`). Member calls run in the constant mode (`invoke`'s `.mcall`), the invocation of the function
  called (a virtual call's final overrider) checked by `Env.callWhy` first (`constMember`), with [class.cdtor]/4,
  [class.abstract]/6, [class.base.init]/18 and [basic.life]/7 by the machine's checks; `dynamic_cast` and `typeid` by
  `dynCastPtr`, `dynCastRef`, `typeidClass` on the snapshot's `dynClasses`, a failure that throws `badCast`
  (`badCastUnreachable`) or `badTypeid`; the constant mode's `type_info` objects one per type on demand (`State.ctinfos`,
  `constTypeInfo`, `Consts.typeInfoCls`; the boundary's `CRoot.typeInfo`, `valOfC`'s stop gone), `type_info::operator==` by the
  types (`constTypeInfoEq`). Outside objects: a usable one gets the records of its completed construction (`dynRecords`), so
  constant destruction of a polymorphic constexpr variable runs; one not usable has a constexpr-unknown dynamic type
  ([expr.const.core]/9, `dynUnknownAt`, `OutsideObj.named`): a virtual call on it the new `NotConstant.virtualUnknown`, a
  `dynamic_cast` or `typeid` `dynUnknown`, reached only through usable pointer values or references S50's [I]
  (`dynUnknownVia`, stops); [I] a reference not usable binds an unspecified object of its type (`State.cunspec`, `unspecObj`),
  so /9's example evaluates as the draft says (`swam.phelps()` constant, `swam.lochte()` not). No event, read or schema field.
  Every earlier outcome, message, layout and log is unchanged but the three `later-` programs lifted
  (`constexpr-fn-polymorphic-local.cpp`, `-member-call`, `-virtual-call`) and the seven catalogue `.ce.cpp` probes now
  ill-formed as their entries claim (`cdtor-virtual-sibling-constant`, `dynamic-cast-cdtor-constant` 1 and 2,
  `-derived-constant`, `dynamic-cast-base-init-constant`, `base-init-call-constant` 1 and 2). Bug of earlier steps found and
  fixed, in both tools (since S46): `constPath` of a member access of a base class subobject through the place of a virtual
  base class (`Env.toBase`'s `TExpr.member`) appended the place, where no value is written, so `constexpr D dd;
  static_assert(dd.v == 7);` with `D : L, R`, `L : virtual V` read 0 ("static assertion failed"), and `constCell` could not walk
  a virtual base class subobject's index; now through the most derived object, as `memberStep`. `Formal/ConstDyn.lean`
  (`snapshot_vtables`, `snapshot_dynClasses`, `vtables_cls`, `dynTables_cls`, `dynObjs_scalar`, `foldRecords_nondyn`,
  `foldObject_nondyn` against S55's form, `dynRecords_nil`, `constMember_ref`, `constMember_call`, `constMember_undefined`,
  `resultAt_typeInfo`, `resultAt_unspec`, `dynUnknownAt_created`) proves the cheap properties; `Formal/ConstCtor.lean`'s
  `objVals_none`, `objVals_some` and `foldObject_build`, `Formal/ConstPtr.lean`'s `resultPtr_created`, `resultVal_created`,
  `Formal/FoldExtend.lean`'s `resultAt_extend_dead` and `Formal/ConstValue.lean`'s `constPath_deref_addr_member` restated;
  `Formal/ConstMono.lean`'s `mono_all` and `constInit_mono` restated for layouts without virtual base classes (S45's value
  through a virtual base class's place was the bug; `constPath_member_root`). Catalogue: `typeid-cdtor-sibling-constant`
  (Clang and GCC), `typeid-constexpr-unknown-reference-parameter` (Clang), `constexpr-virtual-call-virtual-base` (Clang and
  GCC), `constexpr-covariant-return-adjustment` (GCC, an internal compiler error), probe 2 of
  `cdtor-virtual-sibling-constant`, probes 5 and 6 of `constexpr-virtual-base`.
- Unions without an active member and active members without scalars in constant evaluation, and the temporaries of
  constexpr references at termination (S57, MODEL.md 9.1, 9.2 and 14, DESIGN.md component 7 and step 5). A constant object's
  values carry each union's active member as a record at the union's own path ([D] `CVal.unionRec`: the member's index, `-1`
  for none, as the machine's first cell of a union holds it; considered: a list beside `Consts.vals`, a `CVal` case):
  `constVals` (given the object's type) and `tempValsL` record, for each initialization of a subobject, the member of each
  union on its path (`unionMarks`, as `initSub` activates them), a zero-initialization or `build` of a union its first member
  (`zeroMark`); `unionActive` reads the last entry at or below a union (S41's rule without records: `unionActive_old`), so
  `constCell`, `cellWhy` (C++ `constActive`, `activeOf`, both mirrors) read an inactive member as [expr.const.core]/2's
  `inactive`, and `Consts.copyOf` (now given `Layouts`; C++ `withinActive`) copies only from within active members. The
  boundary (`objVals`, C++ `objVals`) gives each union's record before its active member's values, a union without an active
  member its record only ([intro.object]/11, /12; before, a stop); the folded form (`Env.foldLits`, `Env.foldInit`,
  `unionFold`; C++ `unionFold`) turns each record into a step: the member's zero-initialization, or the new
  `TExpr.endActive` (C++ `TK::EndActive`; machine `endActive`, the active member ended as `setActive` ends one) [D]
  (considered: a `build` that does not zero-initialize); `outsideCells` makes outside objects so (`inactiveCells`, C++ in
  `outsideVarF`). So `constexpr A a;` and `A a;` for `struct A { union { int i; long l; }; int k; constexpr A() : k(1) {} };`
  are constant-initialized (S55's stop lifted), a read of `a.i` ill-formed in a constant expression, undefined at run time.
  The termination pass destroys the temporaries of constexpr references with constant destruction after every other object
  with static storage duration ([basic.start.term]/3; `State.staticTemps`, `destroyedLast`, C++ `staticTemps`, `cdTemp`;
  before, just after their reference). A union member of a polymorphic class or of a class with a virtual base class stays
  unreachable (S13's [I] on union members of classes with non-trivial copy constructors), so `dynInUnion`'s stops stay as
  guards. [dcl.init.general]/7 is now the rule of `constexpr A v1;` for a class that is not const-default-constructible (the
  message cited [dcl.constexpr]/6's "shall be initialized"); [I] [intro.object]/12's example calls it OK, against /7
  (candidate Core issue). [I] (not implemented) constant destruction of an object not usable in constant expressions is read
  as decided at the start of termination on its values then (candidate Core issue: the draft does not say when). Bugs of
  earlier steps found and fixed, in both tools: `constexpr U u = {.e = {}};` for `union U { int v; E e; }` made `v` active
  in constant evaluation, so `static_assert(u.v == 0)` was accepted (also of `U{.e = {}}` and of a copy; since S40, S48);
  `{.s = {}}` for a class member `s` made the first member active, so `u.s.a` was called a non-active member's read (since
  S41); `constexpr S x = u.s;` with `u.v` active was constant-initialized from zeros (since S48). No event, read or schema
  field: every earlier outcome, message, layout and log is unchanged but the messages of `ill-constexpr-no-initializer.cpp`.
  `Formal/UnionConst.lean` (`unionActive_record`, `unionActive_below`, `unionActive_nil`, `unionMarks_nil`, `zeroMark_nil`,
  `constCell_inactive`, `cellWhy_inactive`, `copyOf_noUnion`, `unionFold_none`, `unionFold_some`, `mapM_flatten_single`,
  `foldLits_noUnion`, `destroyedLast_noTemp`, `objVals_inactive`) proves the cheap properties; `Formal/BitConst.lean`'s
  `constCell_old` restated for values without records on the way (`unionActive_old`, `prefix_length_lt`),
  `Formal/ConstPtr.lean`'s `foldl_noUnion`, `outsideCells_scalar` and `Formal/ClassTemp.lean`'s `tempValsL_lit`,
  `tempVals_build_lit` restated; `Formal/ConstMono.lean`'s `constInit_mono` holds unchanged. Catalogue:
  `union-no-active-member-constant`, `union-no-active-member-read-constant`, `constexpr-union-no-constituent-values` (GCC),
  `constexpr-reference-temporary-constant-destruction` (Clang).
- [basic.start.term]/3 for objects with static storage duration not usable in constant expressions (S58, MODEL.md 9.1, 9.2 and
  14, DESIGN.md component 7 and step 5). Step 1 (its own commit, snapshot unchanged): the constant mode's inputs at the end of
  translation are tables of the program (`Program.consts`, `callWhys` by function index, not virtual and virtual,
  `potential`, `constexprDepth`, `constexprSteps`; `Env.termTables` in `Elab.finish`), answered by `ConstQuery.ofProgram` on
  the executed program; the constant-value types (`CBase` to `Consts`, `NotConstant`) moved before `Program`. C++:
  `Program.endCallWhy`, `endNotUsable`, `endObjs`/`endScalars`/`endPaths` (what `ConstQuery::outside` answers of each object
  `consts` and `objTypes` know), `endTypeInfoEq`, `endTypeInfoCls`, `endBadCast`, `endUserDtors`, the limits
  (`Sema::termTables` in `DeclSink::end`), `ProgQuery` in machine.cpp (`ConstQuery::sequenced`: `TParam.atEnd`); `NotConst`,
  `ConstScalar`, `notConstMessage` and `notConstStops` in `lang.h`. Considered: a closure in the Lean `Program`, and the C++
  `Sema` kept alive through execution ([D] in MODEL 9.2). Steps 2 to 4: at the start of termination ([basic.start.term]/1)
  each constructed object with static storage duration outside `Program.constDestruction`, within its lifetime, whose
  destruction is not trivial and invokes no function that is not constexpr (`termCandidates`; `Consts.userDtors`; a defaulted
  destructor is constexpr, [class.dtor]/9) gets [expr.const.defns]/3's hypothetical destruction in the constant mode on a copy
  of its cells (`constEvalDestroyCells`, `termCopy`, `termTarget`, `termOutside`, `termFound`; C++ `termEval`, `termCopy`,
  `termTarget`, `termOutside`): its cells, construction states and const flag, a name of it designating the copy
  (`State.cresult`), its pointer values into itself to the copy, into other objects with static storage duration to outside
  objects by their `Obj`s (usable or not by the end's tables; one whose type constant evaluation does not know, an anonymous
  union variable, a non-usable one of its run-time type), into string literal and `type_info` objects to the constant mode's,
  [I] into an allocation whose storage has ended to one whose storage has ended too ([basic.compound]/3, /6); `stopWhy` and
  `constFuel` moved to `Machine.lean`. A rule, policy limits included, means no constant destruction (/4's order); a stop
  stops the program, not in the reference yet, naming the case. The order (`termOrder`): those without constant destruction
  by /4, then those found not usable in constant expressions, then the usable ones with `Program.constDestruction`'s, each
  group in the reverse order of deemed construction ([I]: /3's "after ... any other" cannot hold of two such objects; this
  order lets no destruction that is constant by its E read an object destroyed before it but one usable object found at
  termination reading a later one; candidate Core issue). [I] (S57's, confirmed; candidate Core issue) the property is
  decided once, at the start of termination, on each object's values then. An object whose destruction is trivial keeps its
  lifetime until `kill`, after every destruction; a `type_info` object is never destroyed. Bug of earlier steps found and
  fixed, in both tools: an object with static storage duration whose destructor is defaulted but not trivial (a polymorphic
  class's, or a class's with such a member, a constexpr one too) was destroyed in /4's order, so another static object's
  destructor reading it or calling its virtual function was called undefined (S55's [D] took such a destruction to have no
  effect; Clang and GCC print what the draft gives, `term-defaulted-destructor-constant-destruction.cpp`). No event, read or
  schema field: every earlier outcome, message, layout and log is unchanged (the snapshot of both tools on every program and
  probe had no difference), and no `ub-` program relied on /4's order for such objects. `Formal/TermConst.lean`
  (`ofProgram_callWhy`, `ofProgram_notUsable`, `ofProgram_consts`, `ofProgram_limits`, `program_tables`, `ofProgram_program`,
  `termOrder_nil`, `termFound_nil`, `termCell_int`, `termCell_none`, `termCell_memPtr`, `termCell_dyn`, `termCell_ptr`,
  `termTarget_self`, `termTarget_global`, `termTarget_temp`, `termOutside_known`, `termCandidates_user`,
  `termCandidates_trivial`, `termCandidates_last`) proves the cheap properties; `Formal/ConstMono.lean`'s `constInit_mono`
  holds unchanged. Catalogue: `static-constant-destruction-termination-order` (Clang and GCC binaries follow /4, 4 probes:
  a namespace-scope variable, a block variable, a static data member, a non-constexpr reference's temporary),
  `constexpr-reference-temporary-termination-order` (GCC's binary follows /4, Clang rejects the reference).
- Block variables with static storage duration of reference type and first initialized during termination (S59, MODEL.md
  9.1, 9.2 and 14, DESIGN.md component 7 and step 5). A block variable of reference type declared `static` is elaborated as one
  of another type (`elabVars`, C++ the `isStatic` branch; before, a stop): a `TGlobal` with `block` set, classified where it is
  declared ([basic.start.static]/2, [expr.const.init]/4, /5: `static int& r = g;` constant-initialized, `static int& r = ax;` for
  an automatic `ax` not), potentially-constant and usable in constant expressions in its scope when constant-initialized
  (`Env.potentialRef`; static_assert, enumerators, case labels; [dcl.constexpr]/6 for a constexpr one), the temporaries it
  extends of static storage duration, owned by it and destroyed just after it at its deemed construction ([class.temporary]/6,
  /11, [basic.start.term]/4; a constant-initialized one as if dynamically initialized, S20's [I]), retried after an exception
  ([stmt.dcl]/3), [expr.const.core]/2.2 in the constant mode unless usable; a constexpr one's temporary with constant destruction
  joins `Program.constDestruction` (destroyed only if constructed, [stmt.dcl]/4). After a body, `Env.keepStatics` keeps the
  temporaries block variables extend (`Env.blockTemps`). The termination pass is a worklist (`termPass`, `termMerge`, `termGroup`;
  C++ `TItem`, `termItems`): a block variable first initialized during a destruction (before, a limit), with the temporaries it
  extends, is destroyed after that destruction and before every object whose destruction has not begun, by `termOrder`'s groups,
  newest first ([I] /4 applied to the objects not yet destroyed: the object whose destructor constructed it was initiated first;
  the draft makes no such program undefined, /5 being about variables already destroyed; candidate Core issue; Clang and GCC
  agree, `cabc`); its constant destruction is decided when its initialization completes (`termDecide` through `Ctx.termEval`,
  which `run` sets for the pass; C++ `termConsiderAll` in `StaticInit` while `termQ` is set; `State.termFoundL`, C++ `termFound`;
  [I], S58's extended), joining the last groups by usability. An object destroyed in those groups can construct a block variable:
  a usable one its E passes, or, its real destruction taking a path its E did not, a non-usable one destroyed next (MODEL 9.2).
  Bugs of earlier steps found and fixed in the reference (the C++ tool had them right): a jump past a block variable with static
  storage duration with an initializer was called ill-formed ([stmt.dcl]/2 is about automatic variables; `TStmt.nonVacuous`,
  since the first commit); the temporaries block variables extend were forgotten after their function's body, so
  `constexpr int f() { static constexpr P p{4}; return p.m; }` with a reference member stopped in `static_assert(f() == 4)` (since
  S52). No event, read or schema field: every earlier outcome, message, layout and log is unchanged but
  `later-static-local-ref.cpp`'s (now `static-local-ref.cpp`, exit 3). `Formal/StaticBlock.lean` (`elabVars_static`,
  `nonVacuous_staticInit`, `nonVacuous_decl`, `blockTemps_none`, `termDecide_none`, `termMerge_nil`, `termMerge_zero`,
  `termOrder_groups`, `termCandidates_eq`) proves the cheap properties; `Formal/TermConst.lean` and `Formal/ConstMono.lean`'s
  `constInit_mono` hold unchanged. Catalogue: `block-static-extended-temporary-unwind` (Clang and GCC leak the temporary a
  reference member binds when a block variable's initialization throws, 2 probes),
  `constexpr-block-reference-temporary-constant-destruction` (Clang and GCC reject), probes 5 to 7 of
  `static-constant-destruction-termination-order`.
- Union members of classes with non-trivial special members (S60, MODEL.md's union section, 9.1, 9.2 and 14, DESIGN.md
  component 7 and step 5): S13's stop is gone; a union-like class's special members follow the draft's variant-member rules
  in both tools (`elabClass`): a defaulted copy constructor deleted by a variant member whose selected copy constructor is
  not trivial or by any subobject's deleted or inaccessible destructor ([class.copy.ctor]/10, `Env.variantCopyNontrivial`),
  a defaulted assignment operator by a variant member's non-trivial one ([class.copy.assign]/7), a defaulted default
  constructor only by non-variant subobjects (a union's anonymous union members) or a subobject with a default member
  initializer whose destructor is deleted or inaccessible ([class.default.ctor]/2), a defaulted destructor of a non-union
  class only by non-variant subobjects, its anonymous union members included, and of a union by /7's second union rule
  (`Env.unionDtorDeleted`; the first not applied, the CWG2999/CWG3189 policy), a union's destructor and default constructor
  trivial whatever its members ([class.dtor]/8, [class.default.ctor]/3; `Env.membersTrivialDtor`); a union's destructor
  destroys no member, a class's no anonymous union member (/13, unchanged). [I] [class.base.init]/14 potentially invokes the
  destructors of the variant members the initialization knows to be initialized only (`Env.knownVariants`: nominated by a
  mem-initializer, else with a default member initializer), and [except.ctor]/3 destroys them on an exception (`TExpr.done`;
  in aggregate initialization an anonymous union element's variant member, `Env.anonDone`); Clang and GCC agree. The
  machine: a member function called for a member of a union that is not its active member is undefined ([basic.life]/7,
  `checkLifetimeCall`, both tools). Constant evaluation: `dynInUnion`'s two stops are gone; the folded form of a completed
  construction and a usable outside object get the records of the dynamic objects within each union's active member only
  (`Layouts.dynObjsActive`, `dynObjsA`, C++ `Layouts::dynObjs` with `act`; `Env.foldRecords` takes the values; `dynRecords`
  reads the union records from the cells), so constexpr unions with polymorphic members, their virtual calls,
  `dynamic_cast` and `typeid` run and namespace-scope ones are constant-initialized. No event, read or schema field: every
  earlier outcome, message, layout and log of both tools is unchanged (no program reached the stops). Bugs of earlier steps
  found and fixed, in both tools: a union whose member's class has a non-trivial default constructor, and a class with such
  a union as a member or an anonymous union member, had a non-trivial default constructor, so `v.c.u.i = 2` created no member
  (undefined) and a jump past `X x;` was ill-formed (since S13, S36; [class.default.ctor]/3's union clause); a non-virtual
  member call, and a user-provided assignment operator, on a member that is not the active one ran (since S13).
  `Formal/VariantSpecial.lean` (`membersTrivialDtor_union`, `membersTrivialDtor_nonunion`, `unionDtorDeleted_nonunion`,
  `unionDtorDeleted_plain`, `variantCopyNontrivial_member`, `variantCopyNontrivial_nonunion`, `variantCopyNontrivial_trivial`,
  `knownVariants_plain`, `partsOf_trivial`, `dtorPlanOf_union`, `dynAny_dynObjsA`, `dynObjsA_eq`, `dynObjsActive_eq`) proves
  the cheap properties; `Formal/ConstDyn.lean`'s `foldRecords_nondyn`, `dynRecords_nil` and `Formal/ConstCtor.lean`'s
  `foldObject_build` restated; `constInit_mono` holds unchanged. Catalogue: `union-variant-member-destructor`,
  `union-variant-member-deleted-destructor` (Clang and GCC keep the rules before P3074R7), probes 3 to 5 of
  `union-variant-member-default-constructor`, `constexpr-call-inactive-union-member` (GCC). docs/UNCLEAR.md, started here:
  [class.dtor]/7's two union rules, /7 and /8 for a class's anonymous union member, [class.base.init]/14 for variant members,
  [except.ctor]/3 in aggregate initialization.
- Explicit destructor calls and pseudo-destructor calls (S61, MODEL.md's destructor section, 9.1, 9.2 and 14, DESIGN.md component
  7 and step 5): after `.` and `->`, `~ type-name` and `nested-name-specifier ~ type-name`, and the qualified-id `N::~T` as
  `(*this).N::~T` ([expr.prim.id.general]/2), are `Expr.dtorName` in both parsers (`Parse.dtorAccess`, `dtorShape`,
  `nestedWithPrefix`, `dtorTypeLookup`, `foundType`, `dtorName`; C++ `dtorShape`, `dtorTypeLookup`, `dtorName`, `nestedName`'s new
  `stop`), with the lookups of the type-name the parser can make ([basic.lookup.qual.general]/4: types only, discarded where
  nothing or something ambiguous is found; in the scope of the nested-name-specifier's own nested-name-specifier, else
  unqualified) and whether it is member-qualified; `~decltype(...)` and a splice stop, `~int` and a namespace before `~` are
  ill-formed, `~X()` stays the unary operator. No event, read or schema field. Semantic analysis (`Env.dtorCallOf`, C++
  `dtorCallOf`): only as the postfix-expression of a call with no arguments; the member-qualified name also searched in the object
  expression's class at the point (`Env.dtorClassLookup`: its injected-class-name, then its member types with their access,
  `Lookup.memberTypeAccessibleAt`, C++ `memberAccessibleAt` with an `AtView`); the type-name shall denote the lookup context, cv
  ignored; a class object expression complete, the destructor's class it or (qualified) a base class, the destructor not deleted
  and accessible ([class.dtor]/14, [class.protected]/1), a prvalue materialized; virtual iff unqualified and the destructor virtual
  (`dtorVCall`): `TExpr.dtorCall cls fn obj vc` (C++ `TK::DtorCall`); a scalar one the pseudo-destructor of that same type
  ([expr.ref]/4), `TExpr.pseudoDtor` (C++ `TK::PseudoDtor`); both void prvalues, given to the constant mode by `whyNot`. The
  machine (`.dtorCall`, `.pseudoDtor`; C++ in `evalR`): [class.dtor]/16 (an object of another class undefined), [class.dtor]/18
  (one whose lifetime ended undefined), the member-call checks, a virtual call's final overrider by the record of the dynamic type
  (`virtualFinal`, factored out of `.mcall`'s evaluation in both tools), `destroyObj` in complete-object mode only for an object
  that is not a base class subobject ([class.dtor]/13), then `endLifetime`: the active member of a union leaves it without one
  (`endActive`), any other object gets an entry in the new `Alloc.ended` (C++ `endedEntries`); an access to or within one is
  undefined ([basic.life]/8, `checkEnded` in `readAt`, `readUChar`, `writeAt`), a member call too ([basic.life]/7), and an implicit
  destruction of a class object at or within one ([class.dtor]/18, [basic.life]/11; `checkDestroyEnded` in `destroyObj`,
  `destroyAll`, the termination pass, C++ `full()`'s loops); [I] for a trivial destructor too, [I] not for a scalar after a
  pseudo-destructor call (docs/UNCLEAR.md); `termCopy` copies the entries. In the constant mode, [expr.const.core]/2's bullet for
  an object whose lifetime did not begin within the evaluation is the new `NotConstant.destruction` (C++ `NotConst::Destruction`).
  Bugs found and fixed: none in earlier steps' outcomes (every earlier outcome, message, layout and log of both tools is
  unchanged, no earlier test reached the two member-access stops); during development the class search for the type-name did not
  check the access of a private member typedef (`u.s.~M()`, both tools; Clang and GCC reject it), now `memberTypeAccessibleAt`.
  `Formal/DtorCall.lean` (`dtorAccess_some`, `dtorAccess_head`, `dtorAccess_other`, `dtorShape_ident`, `dtorAccess_ident`,
  `dtorShape_ident_colon`, `foundType_some`, `dtorTypeLookup_type`, `dtorVCall_qualified`, `dtorVCall_virtual`,
  `whyNot_dtorCall`, `whyNot_pseudoDtor`, `constexprCall_machine`, `endedAlong_nil`, `endedWithin_nil`, `stateOf_ended`,
  `clear_get_first`) proves the cheap properties; `constInit_mono` and the S56 to S60 proofs hold unchanged. Catalogue:
  `explicit-destructor-call-base-subobject-virtual-base` (Clang and GCC destroy the virtual base class subobject in a qualified
  call for a base class subobject, 2 probes), `destructor-name-base-class-unqualified` (GCC accepts `d.~B()`),
  `pseudo-destructor-block-exit-constant` (Clang and GCC, against the [I]). docs/UNCLEAR.md: [class.dtor]/18 against
  [basic.life]/11 for trivial destructors, [stmt.dcl]/2 for scalars after a pseudo-destructor call, [basic.lookup.qual.general]/1
  against its /4's examples (scalar nested-name-specifiers).
- Placement new-expressions with the implementation's `<new>` (S62, DESIGN.md components 7 and 12, MODEL.md 3, the destructor and
  union sections, 9.1, 9.2 and 14): `lib/include/new` in the subset (`std::size_t` as `unsigned long`, `bad_alloc`,
  `bad_array_new_length`, `destroying_delete_t`, `align_val_t`, `nothrow_t`, the interference sizes 64, policy entries; the
  allocation and deallocation functions of [new.syn], the non-allocating forms `constexpr` and defined), its operator-function-ids
  and `noexcept` on functions that are not members accepted by origin only (`Parse.declaratorN`, `FunDef.noexcept`); the names it
  cannot declare (`nothrow`, `new_handler`, `get_new_handler`, `set_new_handler`, `launder`) stop when a lookup finds nothing
  (`Parse.newOmitted`, `State.isStdScope`, `State.stdDeclared`); a use of `operator new`/`operator delete` by its
  operator-function-id stops (before, "expected an expression", a bug). Both parsers: a new-expression at the keyword `new`, after
  `::` or not (`Parse.newExpr`, C++ `newExpr`; `Expr.newE`, `EKind::NewE` with its point), [dcl.ambig.res]/2's note for the `(`
  after `new`, arrays and placeholders stopping; no event, read or schema field. Semantic analysis (`.newE`, C++ `Sema::newExpr`):
  [expr.new]/1's allocated type, /20's argument list and overload resolution on the global search's functions at the point
  (`Env.globalFns`; without `<new>` the implicit declarations of [basic.stc.dynamic.general]/2, which no placement argument fits,
  MODEL 3 [D]), an allocating form a stop, the initialization of /24 (`newInits`), the deallocation function of /28 to /30
  recorded: `TExpr.placementNew` (C++ `TK::PlacementNew`), a prvalue of type pointer to the allocated type with its cv. The
  machine (`placeTarget`, `reuseAt`, `vacate`): the non-allocating form performed by the machine, null undefined
  ([expr.new]/22), the object of the allocated type a complete object or a subobject that is not potentially-overlapping of an
  object within its lifetime ([intro.object]/2) replaced at its path ([basic.life]/9, /10), its storage reused before the
  new-initializer ([basic.life]/2: the union member made active, the cells indeterminate, `Alloc.indet`, C++ `Cell::indet`;
  states, ends of lifetimes and vacant places gone), a const complete object with static or automatic storage duration undefined
  (/12), an exception leaving the storage without an object (`Alloc.vacant`; [basic.life]/8, /11); every other case a stop naming
  it. Constant mode: [expr.const.core]/2.20's bullet, `NotConstant.placementNew` (C++ `NotConst::PlacementNew`). [I]s
  (docs/UNCLEAR.md): a default-initialized new object's value indeterminate ([basic.indet]/1); the object in a const member's
  storage const; a member of an object under construction not replaced ([intro.object]/2). Bug fixed: `operator new(4)` was called
  ill-formed (now a stop). Every earlier outcome, message, layout and log of both tools is unchanged but those of the three
  programs that stopped on `new` or `#include <new>` (`later-placement-new-union-member.cpp`, now `placement-new-union-member.cpp`,
  running; `later-new-array.cpp` and `later-new-delete.cpp`, stops narrowed). `Formal/PlacementNew.lean` (`unary_new`,
  `unary_global_new`, `unary_keyword_other`, `placementParams_eq`, `whyNot_placementNew`, `vacantAlong_nil`, `indet_nil`,
  `stateOf_new`, `clearRange_outside`, `filterBelow_keeps`) proves the cheap properties; the S56 to S61 proofs and
  `constInit_mono` hold unchanged. Catalogue: `constexpr-placement-new-const-object`, `constexpr-placement-new-default-init-write`
  (GCC), `constexpr-placement-new-const-member` (Clang), `constexpr-placement-new-const-modification`,
  `constexpr-placement-new-base-subobject`, `constexpr-placement-new-member-under-construction` (Clang and GCC). docs/UNCLEAR.md:
  [basic.indet]/1 for placement new into existing storage, [intro.object]/2 for an object under construction,
  [basic.type.qualifier]/1 for a const member's storage.
- Non-placement new-expressions and delete-expressions of single objects with dynamic storage duration (S63, DESIGN.md
  components 1, 7 and 12, MODEL.md 3, the destructor section, 9.1, 9.2 and 14): a delete-expression in both parsers, a
  unary-expression at `delete` after `::` or not (`Parse.deleteExpr`, C++ `deleteExpr`; `Expr.deleteE`, `EKind::DeleteE` with its
  point), `delete [ ]` a stop; no event, read or schema field. Semantic analysis: a new-expression without a new-placement whose
  overload resolution selects `operator new(std::size_t)`, or whose search finds nothing (the implicit declaration of
  [basic.stc.dynamic.general]/2, no `FunId`, MODEL 3's [D]), is `TExpr.newObj` (C++ `TK::NewObj`) with S62's checks and
  initialization (`newInits`, C++ `newInitsOf`) and the deallocation function of the exception path (`Env.usualDealloc`:
  [expr.delete]/9 selects `operator delete(void*, std::size_t)` for a complete type), no destructor potentially invoked
  ([expr.new]/26); the other allocating forms stop, naming them. A delete-expression (`.deleteE`, C++ `Sema::deleteExpr`): a
  class operand ill-formed (no conversion functions), the lvalue-to-rvalue and array-to-pointer conversions ([basic.lval]/6), an
  operand not of pointer to object type ill-formed with the rule ([expr.delete]/1: `void*`, a pointer to function, an integer,
  `std::nullptr_t`), a pointer to an array type a stop, an incomplete class ill-formed (/4), the destructor potentially invoked
  (deleted or inaccessible ill-formed, /5, [class.dtor]/14), virtual iff virtual; the class-scope searches find nothing (MODEL
  14): `TExpr.deleteObj` (C++ `TK::DeleteObj`). The machine performs the replaceable functions (DESIGN.md component 7's [D]): a
  new allocation marked `Alloc.dynamic` (C++ `Alloc::dynamic`), its cells indeterminate unless zero-initialized first, initialized
  in place as a declaration, deallocated when an exception leaves the initialization ([expr.new]/27), never destroyed implicitly;
  `delete` of the null pointer value does nothing, otherwise undefined with the rule in the message for a pointer not to an
  object of such an allocation or a base class subobject of one ([expr.delete]/2: automatic, static, members, past the end,
  placement new in other storage), storage already deallocated ([new.delete.single]/10), a base class without a virtual
  destructor (/3), an object whose lifetime ended ([class.dtor]/18); then the destructor (a virtual one's final overrider,
  `virtualFinal`, the most derived object in complete-object mode) and the deallocation (`kill`): later indirections are
  [basic.compound]/6's (`liveAlloc`), comparisons S53's implementation-defined [I] (a policy entry now). Policy entries
  (component 1, no option): allocation never fails, calls never omitted or combined, no deallocation call for null; the sized
  function is the draft's choice. Constant mode: [expr.const.core]/2.20's first sub-bullet at the end of each evaluation
  (`leaked`, `NotConstant.newStorage`), /2.21 at a delete-expression whose operand's storage is not of dynamic storage duration
  (`NotConstant.deleteStorage`; [I] also the null pointer value, by the letter, catalogue `constexpr-delete-null-pointer`), a
  result into such storage `NotConstant.dynamicResult` ([expr.const.init]/2); at termination a pointer into a live dynamic
  allocation in an object whose constant destruction is decided stops. Behaviour changes: `later-new-delete.cpp` (stop at
  `delete`) is `new-delete-scalar.cpp`, exit 3; `later-placement-new-nonplacement.cpp` (stop at the allocating form) is
  `new-delete-scalar-header.cpp`, exit 0; every other outcome, message, layout and log of both tools is unchanged (snapshot
  compared). Tests: 32 run (the two lifted), 26 ill-, 14 ub-, 6 later-. `Formal/NewDelete.lean` (`unary_delete`,
  `unary_global_delete`, `deleteExpr_array`, `allocParams_ne_placement`, `usualDealloc_params`, `whyNot_newObj`,
  `whyNot_deleteObj`, `killOne_other`, `killOne_live`, `leaked_none`, `termCandidates_constructed`) proves the cheap properties;
  `Formal/PlacementNew.lean`'s `unary_keyword_other` and `Formal/FoldExtend.lean`'s `resultAt_extend_dead` restated;
  `constInit_mono` holds unchanged. Catalogue: `delete-void-pointer`, `constexpr-delete-base-non-virtual` (GCC),
  `delete-array-operand` (Clang), `constexpr-delete-null-pointer` (Clang and GCC). docs/UNCLEAR.md: [expr.const.core]/2 for the
  delete of a null pointer, [expr.delete]/2 for a pointer a placement new-expression gave, [basic.compound]/6 for comparisons of
  pointers into deallocated storage in constant expressions.
- Array new-expressions and array delete expressions with dynamic storage duration (S64, DESIGN.md components 1, 7 and 12,
  MODEL.md 3, 9.1, 9.2 and the destructor section of 14): both parsers take a noptr-new-declarator after the new-type-id's
  ptr-operators, `[ expression ]` (a comma expression in `new int[a, b]`) or `[ ]`, then literal later bounds (`arraySuffix`, the
  others a stop), a parenthesized nofun-type-id of an array type (`new (int[2])`, `new (int[])`), and `delete [ ]` cast-expression
  (`Parse.newExpr`, `deleteExpr`; `Expr.newArr`, `Expr.deleteArr`, C++ `EKind::NewE`/`DeleteE` with `newArr`); no event, read or
  schema field. Semantic analysis (`.newArr`, C++ `Sema::newArrayExpr`): the element type's checks, [expr.new]/26's destructor
  potentially invoked for elements of class type, the bound omitted ([expr.new]/7: from the initial elements, a string-literal's
  '\0' counted; no new-initializer ill-formed, `()` a stop) or converted to std::size_t (/8: integral and unscoped enumeration
  types; a scoped enumeration, a pointer, `std::nullptr_t`, a class ill-formed; a floating-point type a stop), a potentially
  evaluated core constant expression's invalid values ill-formed (less than zero, over the maximum size, more initializers than
  elements; `Env.constValue`, the constant mode included), the first `k` elements by the new-initializer (`newInits`) and the rest
  as /9's hypothetical element (`newRestInits`, copy-initialized from `{}`, value- or default-initialized), checked for a run-time
  bound always; `operator new[]` by overload resolution on `(std::size_t)` (its implicit declaration without `<new>`, MODEL 3);
  the exception path's and the delete's `operator delete[]` by [expr.delete]/9 (`Env.usualDeallocArray`: sized for a class with a
  non-trivial destructor, otherwise the policy's unsized one): `TExpr.newArray` (C++ `TK::NewArray` with `Program.newArrs`), a
  prvalue of pointer to the element type; `.deleteArr` (C++ `Sema::deleteArrayExpr`) with S63's checks, a pointer to an array type
  the elements of a multidimensional array, the elements' destructor potentially invoked and never virtual ([expr.delete]/3):
  `TExpr.deleteArray` (C++ `TK::DeleteArray`). At the end, `throw std::bad_array_new_length()` by the class's keys
  (`Program.badArrayNewLength`, as `badCast`; none without `<new>`). The machine: the bound first, checked (`newArrayValid`:
  negative, over `maxObjectSize` 2^63 - 1 bytes, too many initializers) before any allocation, an invalid one throwing that
  exception (a stop without `<new>`); one allocation "array of n T" (`Alloc.arrayNew`; over `newArrayCellLimit`, 2^20 cells, a
  limit), indeterminate, the first `k` elements then each later one initialized, an exception destroying the completed ones in
  reverse order and deallocating; the result the initial element's pointer, past the end for an array of no elements (MODEL 9.1
  [D]; two of them compare unspecified by [expr.eq]/4.1, [I]); `delete[]`: null nothing, undefined with the rule for every pointer
  but the initial element's of an array new-expression's array object (a non-array one's, `p + 1`, automatic, static and member
  arrays), storage deallocated before ([new.delete.array]/9), a base class subobject of the initial element (/3), then the elements
  destroyed in decreasing order with S61's checks, a destructor that throws `std::terminate`, then `kill`; `delete` of an array
  new-expression's pointer undefined with /2's message. Constant mode: S63's bullets for arrays (`leaked`, `deleteStorage`), the
  mismatched forms undefined, an invalid bound met in an evaluation [expr.const.core]/2's exception bullets
  (`NotConstant.badArrayNewLength`, `.badArrayNewLengthUnreachable`; within a try block a stop). Policy entries (component 1, no
  option): the maximum object size, the machine's capacity, no array allocation overhead, the unspecified sized `operator delete[]`
  unsized. Behaviour changes: `later-new-array.cpp` (a stop at the noptr-new-declarator) is `new-array-scalar.cpp`, exit 2;
  `later-delete-array.cpp` (a stop at `delete [ ]`) is `ub-delete-array-single-object.cpp`, undefined ([expr.delete]/2); every
  other outcome, message, layout and log of both tools is unchanged (snapshot compared). Tests: 33 run (the lifted one included),
  40 ill-, 14 ub- (the lifted one included), 8 later-. `Formal/NewArray.lean` (`deleteExpr_single`, `deleteExpr_array_iff`,
  `header_one_param`, `usualDeallocArray_params`, `whyNot_newArray`, `whyNot_deleteArray`, `newArrayValid_neg`, `_many`, `_size`,
  `_ok`, `destroy_reverse`, `alloc_not_arrayNew`) proves the cheap properties; `Formal/NewDelete.lean`'s `deleteExpr_array`
  restated; `constInit_mono` holds unchanged. Catalogue: `new-array-invalid-length-bad-alloc` (Clang throws `std::bad_alloc`, 2
  probes), `new-array-scoped-enum-bound`, `new-array-deleted-destructor`, `constexpr-delete-array-base`,
  `constexpr-new-array-char-runtime-bound` (GCC, 2 probes, one an internal compiler error), probe 2 of `delete-void-pointer` (GCC),
  probes 3 and 4 of `zero-length-array` (Clang and GCC). docs/UNCLEAR.md: [expr.eq]/4.1 for arrays of no elements, [expr.new]/7
  for `new T[]()`, [expr.new]/8 for floating-point bounds, [expr.new]/8 with [expr.const.core]/2 for an invalid bound in a
  constant evaluation. Found, not fixed (Next): copy-initialization from `{}` of an aggregate's element or member of a class with a
  user-provided default constructor zero-initializes it first (`S a[2] = {S()}; return a[1].x;` gives 0, where [dcl.init.general]/8
  makes it erroneous), also for array new-expressions' later elements.
- The nothrow and alignment forms of new-expressions, `std::nothrow`, floating-point bounds, `new T[]()`, and the
  zero-initialization before aggregate initialization (S65, DESIGN.md components 1, 7 and 12, MODEL.md 3, 9.1, 9.2 and the
  destructor section of 14). Step 1 (its own commit): an element or member copy-initialized from `{}` whose class has a
  user-provided default constructor, or initialized by its initializer-clause through a user-provided constructor, is not
  zero-initialized ([dcl.init.aggr]/6.2, [dcl.init.list]/3.5, [dcl.init.general]/9.1): both tools zeroed the whole aggregate first
  (S64's found, not fixed: `struct S { int x; S() {} }; S a[2] = {S()}; return a[1].x;` gave 0, now erroneous; an array
  new-expression's later element now indeterminate, undefined); `TExpr.uninit` (C++ `TK::Uninit`) marks such a subobject and the
  zero-initialization before the list zeroes only the largest subobjects without a mark (`Env.markUninit`, `uninitPaths`,
  `Env.zeroOutside`, `Env.zeroSplit`, `Env.buildInits`, `buildZeroes`; C++ the same names); no earlier outcome changed (snapshot
  compared), no test had the bug. `std::nothrow`: the header's `inline const nothrow_t nothrow{};` ([D], component 12: one entity
  with external linkage, not usable in constant expressions, as [new.syn]'s `extern const` declaration; extern declarations stay
  outside the subset), removed from `Parse.newOmitted` (both parsers). Bug found and fixed (both tools, since S48): a copy of an
  object of an empty class not usable in constant expressions was called not constant (`constexpr E c = e;`, `constexpr
  std::nothrow_t c = std::nothrow;`, Clang and GCC accept): it reads no scalar (`Consts.copyOf`, the machine's `readAt`).
  Semantic analysis: [expr.new]/20's resolution factored out (`Env.selectAlloc`, C++ `Sema::selectAlloc`); where it selects
  `operator new(std::size_t, const std::nothrow_t&)`, `operator new(std::size_t, std::align_val_t)`, `operator new(std::size_t,
  std::align_val_t, const std::nothrow_t&)` or an `operator new[]` counterpart (`replaceableForm`), the node is `TExpr.newObj` or
  `TExpr.newArray` with the alignment argument, the `const std::nothrow_t&` argument and their order ([expr.call]/8, written by
  the sequencing step when two or more, the bound among them; C++ `a`, `c`, `seq`); the plain forms `none none .unset`, unchanged.
  The exception path's deallocation function: the nothrow forms' matching placement ones (/30, `Env.placementDealloc`); [I]
  (docs/UNCLEAR.md, CWG2592) the aligned form is a non-placement allocation function ([new.delete.single]/6's "corresponding
  non-placement function"), so the normal lookup's `operator delete(void*, std::size_t)`, whose precondition fails: undefined.
  Other array new-placements keep S64's stop. The machine: the arguments in the recorded order; an alignment value that is not a
  power of two `std::size_t` represents undefined ([new.delete.general]/1, policy entry, component 1); `Alloc.align` (C++
  `Alloc::aligned`), so `delete`/`delete[]` of an aligned form's storage is undefined ([new.delete.single]/11,
  [new.delete.array]/10, `Alloc.deletable`); an invalid bound with a nothrow form the null pointer value, no allocation, no
  exception (/8.2.1), also in the constant mode (a value, MODEL.md 9.2); a nothrow form never fails (component 1), so /22's null
  result only through it. [I]s decided (docs/UNCLEAR.md, S64's "not decided"): `new T[]()` is an array of no elements ([expr.new]/7:
  `()` supplies zero initial elements); a floating-point bound is judged before its conversion (`FloatArith.boundValue`, C++
  `boundValueFloat`): less than zero (`-0.5`) or beyond the maximum size (`1e30`) invalid, a NaN undefined ([conv.fpint]/1),
  otherwise truncated (the node's last field, C++ `NewArr::boundFloat`). Behaviour changes: `later-new-nothrow-object.cpp`,
  `later-placement-new-nothrow.cpp`, `later-new-array-nothrow.cpp` (stops) are `new-nothrow-object.cpp` (exit 0),
  `new-nothrow-scalar.cpp` (exit 3), `new-array-nothrow.cpp` (exit 0); the logs of the 60 programs and probes that include `<new>`
  (the header's `nothrow`); every other outcome, message, layout and log of both tools is unchanged (snapshot compared). Tests:
  step 1's 8; then 12 run (the 3 lifted, with `new-nothrow-class`, `-throwing-constructor`, `-reference`, `new-aligned-leak`,
  `new-placement-argument-order`, `constexpr-new-nothrow`, `-array-nothrow`, `-nothrow-class`, `constexpr-empty-class-copy-not-usable`),
  4 ill-, 6 ub-. `Formal/ZeroInit.lean` (step 1: `markUninit_user`, `markUninit_not_user`, `wholeInit_marked`, `zeroSplit_*`,
  `buildInits_unmarked`, `buildZeroes_*`, `zeroOutside_excluded`, `zeroOutside_outside`, `uninitPaths_nil`) and
  `Formal/NothrowNew.lean` (`seq_newObj_plain`, `seq_newArray_plain`, `kids_newObj_plain`, `replaceableForm_*`,
  `placementDealloc_params`, `deletable_aligned`, `deletable_plain`, `validAlignment_*`, `boundValue_neg`, `boundValue_nan`,
  `newArrayValid_float_neg`, `newOmitted_no_nothrow`) prove the cheap properties; `Formal/NewDelete.lean`'s `whyNot_newObj`,
  `Formal/NewArray.lean`'s `whyNot_newArray`, `Formal/UnionConst.lean`'s `copyOf_noUnion` (for objects with scalars) and
  `Formal/ClassTemp.lean`'s `tempVals_build_lit` restated; `constInit_mono` holds unchanged. Catalogue:
  `nothrow-new-array-invalid-length-throws`, `constexpr-nothrow-new-array-invalid-length`, `constexpr-aligned-new-delete`,
  `new-array-floating-bound` (GCC), `new-array-floating-negative-constant`, `new-array-unknown-bound-value-init` (Clang),
  `new-array-floating-invalid-bound` (Clang and GCC). docs/UNCLEAR.md: [expr.new]/7 and /8's entries decided, [expr.new]/29, /30
  for the aligned form (CWG2592).
- Array placement new-expressions (S66, DESIGN.md components 1, 7 and 12, MODEL.md 3, 9.1, 9.2 and the destructor section of
  14): where `.newArr`'s overload resolution selects `<new>`'s `operator new[](std::size_t, void*)` ([new.delete.placement]/5),
  `TExpr.newArray`'s third field holds the placement argument copy-initialized to `void*` (C++ `NewArr::place`, a field of its own:
  `TK::NewArray`'s `a` is S65's nothrow argument; `Sema::placeOf` in every walker of the node; `lang.h`'s stale comment fixed), the
  exception path's deallocation function `operator delete[](void*, void*)` (/30), the placement argument and a run-time bound
  indeterminately sequenced ([expr.call]/8, the sequencing step); the other array new-placements keep S64's stop. The machine
  (`.newArray`; C++ `TK::NewArray`): an invalid bound gives the null pointer value, the form being non-throwing ([expr.new]/8.2.1;
  `nullOnInvalid`); a null placement argument undefined (/22); no allocation and no overhead (/17, /21's example, by rule: DESIGN
  component 1); the target the array object of the allocated type (cv ignored) whose first element, or which, the placement
  argument points to (`placeArrayTarget`, S62's checks factored out as `placeAt`, C++ the same): a complete array, an array member
  or element, a union's array member made active; `reuseAt` (its allocation update factored out as `reusedAlloc`), the elements
  initialized as the allocating form's, a complete array of const elements const (`constNew`); on an exception the completed
  elements destroyed in reverse, the storage without an object (`vacateArray`: the array's place and each innermost element's in
  `Alloc.ended` and `Alloc.vacant`, so block exit destroying a class array there is undefined, [basic.life]/11); the result the
  initial element's pointer. [I] (docs/UNCLEAR.md) an array of no elements reuses no storage and ends no lifetime, its value the
  placement argument (in the constant mode never allowed: no object is transparently replaceable by it); [I] (docs/UNCLEAR.md)
  [expr.delete]/2 by the pointer value: `delete[]` of either pointer after a placement array new-expression in place of an array
  new-expression's array is defined, of one into automatic, static or member storage undefined. Constant mode: [expr.const.core]/2's
  bullet as S62's (a pointer to the array object or its first element in storage of the evaluation). Every other placement argument
  (another bound or element type, a non-array object, an element other than the first) stops, naming the case. Behaviour changes:
  `later-new-array-placement.cpp` (a stop) is `new-array-placement.cpp`, exit 0; every other outcome, message, layout and log of
  both tools is unchanged (snapshot compared; `Sema::kidsOf` now also visits S65's alignment argument, as `TExpr.kids` does, with
  no outcome changed). Tests: 16 run (`new-array-placement-*.cpp`, `constexpr-new-array-placement-array-pointer.cpp`), 4 ill-, 7
  ub-, 4 later- (`later-new-array-placement-other-bound`, `-element-type`, `-non-array`, `-middle`). `Formal/ArrayPlacement.lean`
  (`seq_newArray_placement`, `seq_newArray_placement_const`, `kids_newArray_placement`, `arrayTarget_same`,
  `arrayTarget_other_bound`, `arrayTarget_other_elem`, `nullOnInvalid_placed`, `nullOnInvalid_nothrow`, `nullOnInvalid_plain`,
  `reusedAlloc_dynamic`, `reusedAlloc_arrayNew`, `reusedAlloc_align`, `reusedAlloc_states_below`, `reusedAlloc_ended_below`,
  `reusedAlloc_vacant_below`, `reusedAlloc_states_keeps`, `leafPaths_scalar`, `leafPaths_class`, `leafPaths_length`,
  `leafPaths_class_array`) proves the cheap properties; `Formal/NothrowNew.lean`'s `seq_newArray_plain` restated for `pl = none`;
  `constInit_mono` holds unchanged. Catalogue: `constexpr-placement-new-array` (Clang, 4 probes), `placement-new-array-invalid-length`
  (Clang and GCC, 2 probes), `constexpr-placement-new-array-invalid-length` (Clang and GCC), `constexpr-placement-new-array-other-bound`
  (GCC), `constexpr-placement-new-array-no-elements` (Clang and GCC). docs/UNCLEAR.md: [expr.delete]/2 for an array placement
  new-expression's result in an array new-expression's storage, [basic.life]/2 with [expr.new]/8 for an array of no elements.
- Calls of the replaceable global allocation and deallocation functions by their operator-function-ids, and storage without
  objects (S67, DESIGN.md components 1, 7 and 12, MODEL.md 3, 9.1, 9.2, 9.4 and 14): `operator new`, `operator new[]`,
  `operator delete`, `operator delete[]`, unqualified or after `::`, are an id-expression in both parsers (`Expr.allocFn`, C++
  `EKind::AllocFn`, `Parse.allocFnId`; S62's stop gone), only as a call's postfix-expression (else a stop); after a
  nested-name-specifier naming a namespace or a class ill-formed ([basic.stc.dynamic.general]/1, `std::operator new` too); no
  event, read or schema field. Semantic analysis: overload resolution among <new>'s declarations at the point or, without them,
  the implicit declarations of [basic.stc.dynamic.general]/2 whose parameter types a program can name (`implicitAllocParams`,
  `Env.selectAllocFn`; MODEL 3's [D]: no `FunId`); the replaceable forms (plain, sized, nothrow, aligned, single and array) are
  `TExpr.allocCall` (C++ `TK::AllocCall`, `AllocParam`; its arguments visited by every walker of a call's), sequenced as a call
  ([expr.call]/8); `operator delete(void*, void*)` and `operator delete[](void*, void*)` ordinary calls of <new>'s definitions;
  an explicit call of `operator new(std::size_t, void*)` or its array form stops ([intro.object]/16: its invocation implicitly
  creates objects). `whyNot` gives `call` ([expr.const.core]/2: not constexpr), so constant expressions with them are ill-formed.
  The machine (DESIGN component 7's S67 [D]): an allocation function makes an allocation of the requested size holding no object
  (`allocStorage`; `Alloc.call` with size and family, `Alloc.noObj`, S65's `Alloc.align`; a zero-size request distinct and
  non-null; beyond the maximum object size a limit); its `void*` compares, converts back and is passed on; `fromVoid` to an object
  type, every access (`liveAlloc`'s `noObjStop`) and pointer arithmetic leaving the first object (`inCallStorage`) stop, implicit
  object creation's choice not being made (MODEL 9.4's [I]: never undefined where a choice could make it defined); a single or array
  placement new-expression at the storage's start creates its first object when it fits (`placeFirst`, `firstObj`; else a stop),
  its exception path leaving the storage empty again (`emptyAgain`); a deallocation function checks [new.delete.single]/10, /11,
  /17, /18 and [new.delete.array]/9, /10, /15, /16 on calls' and new-expressions' storage (`deallocCall`: family, block start,
  alignment, size, not already deallocated) and deallocates (`Alloc.callFreed`), ending the objects' lifetimes without destructors.
  [I]s (docs/UNCLEAR.md): a delete-expression of a placement new-expression's result in such storage satisfies [expr.delete]/2
  (reading (a)), its sized `operator delete` checked against the replaceable call's size; the call's pointer converted after the
  first object's creation points to it; zero created objects still give a pointer to the storage's start. Policy entries (DESIGN
  component 1): allocation never fails, default new alignment 16, and S64's "no array allocation overhead" changed to the Itanium
  array cookie (observable now by `operator delete[](new S[2])` for an `S` with a non-trivial destructor: undefined, as the
  compilers' binaries abort). Behaviour changes: `later-operator-new-call.cpp` and `later-new-array-operator-call.cpp` (stops) are
  `operator-new-call.cpp` and `operator-new-array-call.cpp`, exit 0; every other outcome, message, layout and log of both tools is
  unchanged (snapshot compared). Tests: 29 run, 12 ill-, 20 ub-, 10 later- (`later-operator-new-*`). `Formal/AllocCall.lean`
  (`allocFnId_plain`, `allocFnId_array`, `implicitAllocParams_new`, `_delete`, `_no_align`, `kids_allocCall`, `whyNot_allocCall`,
  `allocCall_not_machine`, `seq_allocCall`, `allocStorage_spec`, `allocStorage_noObj`, `liveAlloc_noObj`, `deallocCall_null`,
  `deallocCall_size`, `firstObj_spec`, `firstObj_large`) proves the cheap properties; `Formal/RefGlv.lean`'s `derefPtr_live`
  restated; `constInit_mono` holds unchanged. No compiler deviation found. docs/UNCLEAR.md: [expr.delete]/2's entry updated,
  [intro.object]/14, /16 (three entries), [basic.stc.dynamic.allocation]/2 for an object larger than the storage,
  [new.delete.single]/11's "allocation function that returned ptr".
- Implicit object creation in the storage an allocation function call returned, chosen at the first operation whose
  definedness depends on it (S68, DESIGN.md component 7, MODEL.md 9.1, 9.4 and 14): semantic analysis records [class.prop]/8's
  implicit-lifetime classes (`ClassInfo.implicitLifetime`, `ClassLayout.implicitLifetime`, both tools; S13's `Env.implicitLifetime`,
  [class.union.general]/5's condition, renamed `Env.unionCreatable`), and the C++ `TK::PtrAdd`/`TK::Index` of the program's operators
  carry their element type (`value`, top bit). The machine: a pointer converted from `void*` to the storage's start before any
  object is there designates the start (`fromVoid` no longer stops); the first access, member access, member function call,
  destructor or pseudo-destructor call, pointer-to-member access, derived-to-base conversion (`resolveAt`, `startPtrAs`) or nonzero
  pointer arithmetic (`startForArith`; `ptrAdd` takes the element type) through type `T` makes implicit object creation's choice
  (`implicitChoose`, `Alloc.implicit`): the maximal array of `T` that fits ([D]), indeterminate ([basic.indet]/1), for a type whose
  creation starts every subobject's lifetime (`createsAlive`); undefined where no choice is defined (a zero-size request's
  indirection, [basic.stc.dynamic.allocation]/2; a type too large for the storage; an access through a class that is not an
  implicit-lifetime class; arithmetic beyond the storage), a stop for implicit-lifetime classes with subobjects that are not and
  for arithmetic on classes that are not. Afterwards the start is read by each use's type (the array, its first element, an object
  pointer-interconvertible with it; `normStart` for comparisons and differences); another type is undefined where no object of a
  type it is type-accessible through can be within its lifetime there (`unrelatedAt`, [intro.object]/9, [basic.lval]/11: the
  annex's int-then-float example), else a stop; a member of an implicitly created union before any member is active: a scalar read
  undefined, anything else a stop (`implicitActive`, docs/UNCLEAR.md). Placement new-expressions: of the element type at the
  start, into the first element ([intro.object]/2, transparent replacement, `implicitPlaceArg`); the scalar a placement
  new-expression created first becomes an implicitly created array's first element on arithmetic (`implicitAround`); another type
  over a live object stops; another type after the object's lifetime ended creates it anew in an allocation of its own for the same
  storage (`reuseAnew`, `Alloc.reuses`, `Alloc.reusedBy`, `canonStart`, `storageRoot`), the old pointers' uses undefined
  ([basic.life]/7, /8, /10). A delete-expression: of storage holding no object undefined ([expr.delete]/2: no new-expression gave the
  value), of an implicitly created array a stop. [I] (docs/UNCLEAR.md) An aggregate whose destructor is deleted is an
  implicit-lifetime class ([class.prop]/8, against [ub:intro.object.implicit.pointer]'s example; Clang and GCC agree); whether
  implicit object creation can create a union with an active member is not decided ([intro.object]/13 against [basic.life]/2); the
  pointer converted before a placement new-expression designates the new object, for a class that is not implicit-lifetime too (an
  implicitly created `W { S s; }`, [intro.object]/2). The constant mode is unchanged (every allocation call is not constexpr);
  `termCopy` copies `Alloc.implicit`. Behaviour changes: `later-operator-new-access-before-object.cpp`, `-pointer-before-placement`,
  `-placement-arithmetic`, `-placement-other-type` (stops) are `implicit-object-access-before-object.cpp`, `-pointer-before-placement`,
  `-placement-arithmetic`, `-placement-other-type` (exit 0); `-zero-size-indirection` is `implicit-object-zero-size-pointer.cpp`
  (exit 0); `-delete-expression-cast` is `ub-implicit-object-delete-expression-cast.cpp` (undefined); `-placement-offset` stops later
  (at the placement into the char array chosen); every other outcome, message, layout and log of both tools is unchanged (snapshot
  compared). Tests: 24 run (`implicit-object-*`, five of them lifted), 11 ub- (one lifted), 8 later- (`later-implicit-object-*`). `Formal/ImplicitObj.lean`
  (`implicitLifetime_aggregate`, `_trivial`, `_userDtor`, `createsAlive_scalar`, `_ptr`, `_array`, `_not_il`, `_class`,
  `implicitArray_size`, `implicitArray_nonempty`, `resolveAt_path`, `resolveAt_noCall`, `canonStart_noReuse`, `startForArith_zero`,
  `startForArith_noCall`, `implicitActive_explicit`, `implicitChoose_zero`) proves the cheap properties; `Formal/RefGlv.lean`'s
  `derefPtr_refLoc`, `derefPtr_live`, `refLoc_state` restated for pointers other than an allocation's start (`notStart`,
  `canonStart_notStart`), `Formal/AllocCall.lean`'s `deallocCall_size` with `reusedBy` none; `constInit_mono` and the angelic lemma
  hold unchanged. No compiler deviation found.
- Objects of another type and at offsets in an object's storage: placement new-expressions reusing a region of it (S69, DESIGN.md
  components 1 and 7, MODEL.md 9.1, 9.4 and 14). A single or array placement new-expression whose placement argument points past the
  end of an object, to an element other than an array's first, to an object of another type, or to a subobject of an object a reuse
  ended (`regionWanted`; at run time only) creates its object in a region of its storage root's storage (`placeRegion`): beyond the
  root's storage a stop, [basic.life]/12 as S62's; an object of its type with exactly that storage (within its lifetime or not, an
  inactive union member included; a complete object, or a subobject whose containing object is within its lifetime) is replaced as
  S62 replaces one ([intro.object]/2, [basic.life]/9, /10: `new (&p) int` is `p.a`, `new (&u.i) float` makes `u.f` active, `new (s.a +
  2) int` is `s.b`); otherwise an allocation of its own (`Alloc.region`, the root's `Alloc.regions`), dynamic storage duration,
  [basic.align]/1 against the policy's alignment of the root's start (`storageBaseAlign`, `alignCase`: misaligned at every address
  undefined, depending on the address a stop; DESIGN.md component 1's S69 entry). The reuse ([basic.life]/2) ends every overlapping
  object within its lifetime in every allocation of the root but those the new object is nested within ([intro.object]/3, /4: an
  array of unsigned char providing storage and the objects it is a subobject of; `endOverlapping`, `regionSurvives`), with
  `Alloc.ended`, `Alloc.reused` and, where a subobject outside the region stays, `Alloc.partly` entries; S62's and S66's own targets
  end the other allocations' objects too (`endOthers`). Afterwards accesses, member function calls and delete-expressions of the old
  objects are undefined ([basic.life]/7, /8), their implicit destruction [basic.life]/11's ([class.dtor]/18 for trivial destructors,
  S61's [I]); a character-type access to them, a copy of an object part of whose storage was reused, and an access to a subobject of
  a partly reused object whose storage was not ([I], docs/UNCLEAR.md, not decided) stop. Addresses are the root's ([expr.eq]/4 by the
  offsets: the old and the new pointer compare equal), the root's storage ends its regions' (`killOne`, C++ `killAlloc`), a
  delete-expression of an object in a region is S67's reading (a) with the root's block and size (`deleteRegion`, `deleteSize`).
  [I] (docs/UNCLEAR.md) [basic.life]/10's window survives the reuse that ended the lifetime: `new (&i) float; new (&i) int(2); return
  i;` is 2. [I] (docs/UNCLEAR.md) a past-the-end placement argument at the next member's address creates the object in that member's
  storage. The union entry of S68 decided ([intro.object]/13 against [basic.life]/2, MODEL.md 9.4's S69 [I]): implicit object creation
  begins no union member's lifetime, so an access through a member of an implicitly created union before any member is active is
  undefined (`implicitActive`). The constant mode is unchanged (`regionWanted` false there; [expr.const.core]/2's placement bullet).
  No event, read or schema field. Behaviour changes, old and new outcome: `later-placement-new-other-type.cpp` (stop) is
  `placement-new-other-type.cpp` (exit 1); `later-new-array-placement-element-type.cpp`, `-non-array`, `-other-bound`, `-middle` (stops)
  are `new-array-placement-other-element-type.cpp` (exit 6), `-non-array` (exit 5), `-other-bound` (exit 7), `-middle` (rewritten not to
  read `buf[0]`, exit 5; the read is `later-storage-reuse-element-not-reused.cpp`); `later-placement-new-past-end.cpp` is
  `placement-new-past-end-next-member.cpp` (exit 8); `later-implicit-object-placement-other-type-live.cpp` is
  `implicit-object-placement-other-type-live.cpp` (exit 0); `later-operator-new-placement-offset.cpp` is
  `operator-new-placement-offset.cpp` (exit 0); `later-implicit-object-union-pointer-write.cpp` is
  `ub-implicit-object-union-pointer-write.cpp` (undefined); `later-placement-new-unsigned-char-storage.cpp` stops at the alignment
  instead; every other outcome, message, layout and log of both tools is unchanged (snapshot compared). Tests: 26 run (the 8 lifted,
  `storage-reuse-*`, `new-array-placement-other-class.cpp`), 9 ub- (one lifted), 5 later- (`later-storage-reuse-*`). `Formal/StorageReuse.lean`
  (`endedCase_old`, `endedCase_none`, `killOne_old`, `killOne_regions`, `regionFits_within`, `alignCase_zero`, `alignCase_one`,
  `regionSurvives_none`, `regionSurvives_provider`, `regionSurvives_keep`, `overlapObjs_ended`, `overlapObjs_disjoint`,
  `exactObjs_outside`, `regionOf_none`, `regionBase_pure`, `reusedAlloc_reused`, `reusedAlloc_partly`) proves the cheap properties;
  `Formal/NewDelete.lean`'s `killOne_other`, `killOne_live` restated (not a region of the killed root; `killRegions_other`),
  `Formal/AllocCall.lean`'s `deallocCall_size` with `region` none, `Formal/AggRef.lean`'s `evalR_downcastRef` by `rfl` (the
  evaluator's equation lemmas exceed the default heartbeats since the allocations' new fields); `constInit_mono` and every other
  proof hold unchanged. Catalogue: `constexpr-placement-new-first-member` (GCC). docs/UNCLEAR.md: [basic.life]/10 after a reuse by
  another type, [basic.life]/2 for a subobject of a partly reused object, [intro.object]/2 for a past-the-end placement argument,
  [intro.object]/13's union entry decided, [expr.delete]/2's entry updated.
- [basic.lval]/11 for scalar accesses and implicit object creation by explicit calls of the non-allocating forms (S70, MODEL.md 9.1,
  9.2, 9.4 and 14, DESIGN.md components 1 and 7 and step 5). Step 1, a bug since the first commit (its own commit, both tools): the
  machine's `checkAccess` accepted every scalar glvalue on every scalar object and moved the cell unconverted (`int x = 257;` read
  through `unsigned char*` exited 257, `-1` through `unsigned*` was not 4294967295, a `float` read through `int*` gave its encoding,
  an `int*` through `long` "internal: integer expected"). Now `typeAccess` (C++ `TypeAccess`): similar types ([conv.qual]/2) the
  value as it is; the corresponding signed or unsigned type ([basic.fundamental]/2, `correspondingB`) and `char` or `unsigned char`
  on a narrow character type (`narrowCharB`) by value, the value of the glvalue's type with the same representation, written back
  as the object's type's ([basic.fundamental]/3, `accessValue` by `convertInt`); `char` or `unsigned char` on another type a stop
  (object representations, DESIGN.md step 4); anything else undefined with the rule; a reference's cell as before. `isCharTy`
  (with `signed char`) split into `accessChar` (`char`, `unsigned char`, [basic.lval]/11's list) for `checkAccess`'s class and array
  case, S68's `unrelatedAt` (its object side `unsigned char` only, [intro.object]/3) and S69's character-type stop; S68's
  `resolveAt` also takes a scalar type-accessible by value at the start of an allocation function call's storage. [expr.add]/6
  (`addSimilar`, also unchecked before: its own example ran): arithmetic on a pointer not similar to the element or object type
  undefined, `char`/`unsigned char` a stop, the start of an allocation function call's storage exempt. [expr.const.core]/2's
  conversion from `void*` in the constant mode (`voidPtrOk`, `NotConstant.voidPtr`, C++ `NotConst::VoidPtr`; also unchecked before,
  so a constant evaluation read an `int` through `unsigned*`): null, or a pointer to an object whose type is similar to the target's.
  [I] no type corresponds to `char`, so `char` through `signed char` is undefined (docs/UNCLEAR.md). Step 2: an explicit call of
  `operator new(std::size_t, void*)` or `operator new[](std::size_t, void*)` is `TExpr.allocCall` with the form's parameters (C++
  `TK::AllocCall`, kinds `Size`, `Ptr`; S67's stop gone), `whyNot` giving the invocation's rule of the header's constexpr
  definition (`Env.callWhy`). The machine (`nonAllocCall`, `nonAllocAt`): in the constant mode the argument, nothing created
  ([intro.object]/16's "Except during constant evaluation"); at run time the null pointer value itself ([I]), the start of an
  allocation function call's storage holding no object itself (S68's choice unchanged), and a pointer to an object within its
  lifetime a pointer to the start of an allocation standing for the region (the size argument's bytes there, [I]; `Alloc.viewOf`
  with the argument, `Alloc.region`, `call`, `noObj`; C++ `Alloc::view`, `viewDone`, `viewPtr`), its objects chosen at the first
  operation through a type (`viewChoose` from `resolveAt` and `startForArith`): the empty set where the argument's object gives the
  operation defined behavior (`viewTarget`; the pointer reads as the argument from then on, `canonStart`), else the maximal array of
  the type in an array of unsigned char providing storage whose bytes are all indeterminate or all erroneous ([basic.indet]/1; a
  region allocation as S69's, the overlapped elements ending their lifetimes), else undefined where no object of the type can be
  created there (too large, not an implicit-lifetime class, misaligned at every address), else a stop naming the case; no lifetime
  ends at the call. A placement new-expression on such a pointer takes the empty set (`commitView`). Step 3 ([intro.object]/16's
  first sentence, MODEL.md 9.4's S70 [I]): the objects an array of unsigned char creates when its lifetime begins are the empty set,
  no subset operation but the non-allocating call reaching them (a pointer from `void*` still points to the element). Step 4: the
  partly reused subobject stays not decided ([basic.life]/7, /8 apply only "before the storage ... is reused", itself unclear for
  partial reuse; docs/UNCLEAR.md's entry extended). No event, read or schema field. Behaviour: step 1's snapshot of both tools
  unchanged on every program and probe; step 2's unchanged but `later-operator-new-non-allocating-call.cpp` (a stop), now
  `operator-new-non-allocating-call.cpp` (exit 0). Tests: step 1's 5 run (`type-access-*`), 11 ub-, 1 ill-, 3 later-; step 2's 8 run
  (`operator-new-non-allocating-*`, `constexpr-operator-new-non-allocating-call.cpp`), 2 ill-, 2 ub-, 3 later-. `Formal/TypeAccess.lean`
  (`typeAccess_self`, `accessValue_self`, `typeAccess_cv`, the `.bad`, `.value` and `.repr` cases, `correspondingB_bits`,
  `counterpart_inverse`, `nonAllocCall_const`, `nonAllocCall_null`, `nonAllocAt_start`, `nonAllocCall_start`, `ptr_whole_self`,
  `canonStart_view_done`, `commitView_spec`, `commitView_other`, `viewChoose_none`) proves the cheap properties;
  `Formal/ImplicitObj.lean`'s `resolveAt_noCall`, `canonStart_noReuse` and `Formal/AllocCall.lean`'s `whyNot_allocCall`,
  `deallocCall_size` restated (`whyNot_nonAlloc` new); `constInit_mono` and every other proof hold unchanged. Catalogue:
  `constexpr-void-pointer-interconvertible-member` (GCC). docs/UNCLEAR.md: [basic.lval]/11 for `char` and `signed char`, [expr.add]/6
  for `unsigned char*` arithmetic, the non-allocating form's region and zero-object result, its null argument, [intro.object]/16's
  arrays of unsigned char; the [intro.object]/16 non-allocating entry and the partly reused subobject's updated.
- Implicit object creation's choice beyond the first maximal array (S71, MODEL.md 9.1, 9.4 and 14, DESIGN.md component 7 and
  step 5). [intro.object]/13's note: the outermost subobjects of an implicitly created object that are not of implicit-lifetime types,
  and its reference members ([basic.life]/3), are not begun: entries of `Alloc.ended` marked `Alloc.unbegun` (C++ `Alloc::unbegun`;
  `unbegunPaths`, `elemUnbegun`, `unbegunIn`, both tools), so accesses, member function and destructor calls, destruction and copies
  reaching them are undefined ([basic.life]/3, /7, /8) and a placement new-expression there creates them ([intro.object]/2,
  `reusedAlloc` dropping the entries); aggregates with members of polymorphic classes, classes with user-provided destructors or
  reference type, and for arithmetic arrays of classes that are not implicit-lifetime classes ([basic.types.general]/8), are created.
  A placed class object at the start of an allocation function call's storage becomes at arithmetic from it the first element of an
  array that is an allocation of its own (`classAround`, `Alloc.around`, `.aroundOf`; `aroundPtr` in `ptrAdd`, `aroundNorm` in
  `normStart`, `killOne`/`killAlloc`; no pointer into the object changes). The choice of an array of a scalar type used only through the
  storage's start (`Alloc.arith`, `markArith`) is revised in place to the maximal array of a later type whose object
  pointer-interconvertible with its first element, of the old type or type-accessible through it, takes its value (`implicitRevise`,
  from `resolveAt0` and `startForArith`). A delete-expression of a placement new-expression's first element of an implicitly created
  array deletes it (`Alloc.placedFirst`, `viaElem`: under every member of `K` the same outcome), of an implicitly created one is
  undefined ([expr.delete]/2). A static_cast to a derived class of the start holding no object chooses an object of it (`startPtrAs`),
  undefined for one that is not an implicit-lifetime class. [I]s (docs/UNCLEAR.md): reference members and non-implicit-lifetime
  subobjects not begun ([intro.object]/13, [basic.life]/3); "a suitable created object" may be a subobject ([intro.object]/14, the
  revision's `unsigned`-then-`S` case); [expr.delete]/2 for an array element a placement new-expression created (reading (a)). Bug
  found and fixed, both tools (since S62, S63): a read through `unsigned char` of an indeterminate value of an object a placement or
  non-placement new-expression created was called undefined, also where [basic.indet]/2 makes it defined (`unsigned char c = *p;`): it
  stops now, as S68's did for implicitly created objects. No event, read or schema field. Behaviour: the snapshot of both tools on
  every program and probe is unchanged but `later-implicit-object-delete-after-access.cpp`, `-non-implicit-lifetime-member`,
  `-not-implicit-lifetime-arithmetic`, `-other-type-after-choice`, `-placement-class-arithmetic` (stops), now
  `implicit-object-delete-after-placement.cpp`, `implicit-object-non-implicit-lifetime-member.cpp`, `-not-implicit-lifetime-arithmetic`,
  `-other-type-after-choice`, `-placement-class-arithmetic` (exit 0), and `later-implicit-object-representation.cpp`'s stop (now
  naming the object representation). Tests: 18 run (the 5 lifted), 8 ub-, 3 later-. `Formal/ImplicitChoice.lean`
  (`implicitLifetimeTy_array`, `_ref`, `unbegunPaths_scalar`, `_ptr`, `_union`, `_not_il`, `elemUnbegun_not_il`, `_scalar`,
  `unbegunIn_whole`, `_none`, `_mem`, `markArith_explicit`, `implicitRevise_noCall`, `_arith`, `_placed`, `classAround_noCall`,
  `aroundPtr_other`, `_first`, `aroundNorm_none`, `_start`, `_sub`, `implicitArray_maximal`) proves the cheap properties;
  `Formal/NewDelete.lean`'s `killOne_other`, `killOne_live` and `Formal/StorageReuse.lean`'s `killOne_old`, `killOne_regions` restated
  for `Alloc.around`; `constInit_mono`, `Formal/Angelic.lean` and every other proof hold unchanged. No compiler deviation found.
  docs/UNCLEAR.md: new, [intro.object]/13 with [basic.life]/3, [intro.object]/14 with [expr.static.cast]/12; updated, [expr.delete]/2
  (probes 8, 9) and [basic.life]/2's partly reused subobject (probes 4 to 7, the CWG list checked: no issue, CWG1530, 2721, 2960
  related; a proposed resolution for each reading; still not decided).
- Indeterminate and erroneous values of unsigned char through [basic.indet]/2's defined uses (S72, MODEL.md 9.1, 9.2 and 14, DESIGN.md
  component 7 and step 5). Commit 1 ([expr.cond]/7.1, a bug since conditionals entered the subset): a prvalue conditional whose
  operands have the same arithmetic type is of that type (both tools promoted `b ? c : (unsigned char)2` to `int`;
  `cond-same-type-promotable.cpp`). Commit 2, behaviour-preserving (snapshot unchanged): `TExpr.ucharValue` (C++ `TK::UCharValue`),
  written by semantic analysis around each lvalue-to-rvalue conversion and call of an unsigned ordinary character type (`Elab.ucharLike`:
  `unsigned char`, and `char` where its underlying type is unsigned, [I]) evaluated where /2 lets an indeterminate or erroneous value be
  produced (`Elab.carry`, top-down from `convertTo`'s and `argStd`'s conversions to the type, the implicit memberwise copies' members,
  `discard`, a handler's variable, through prvalue conditionals and commas of the type; `convertDirect`'s `carried` false for a cast,
  whose own position decides), transparent to every walker (`kids`, the sequencing step, `constEval`, `whyNot`, `odrUses`,
  `numberExt`). Commit 3: the machine carries the value as `Val.unset` (C++ `VK::Unset`; `readCarry`, `carryCell`; a marked call
  unchecked, an unmarked one's value checked by `noUnset`; `readUChar` and `.assign`'s case gone), stored as a cell without a value with
  or without `Alloc.indet` (`storeVal`'s `indetCells`, `place`), so S71's stop on an indeterminate unsigned char read is gone: an
  unmarked read is undefined (`indetUCharRead`) or erroneous as before, any other consumer of a carried value too (`unsetStop`); the
  memberwise copy of a class (`copyCells` with `Alloc.indet`) carries an unsigned char member's or a union's indeterminate value and is
  undefined for another scalar's (S62's stop gone; [I], CWG2264); the constant mode the same, a result holding one
  `NotConstant.erroneousResult` ([expr.const.const]/4). [I]s: `char` counts when unsigned; a return statement initializes the call's
  result whatever its use ([stmt.return]/2); the memberwise copy of an indeterminate `int` member is undefined. No event, read or schema
  field. Behaviour: every earlier outcome, message, layout and log is unchanged but `later-indeterminate-unsigned-char-initialization.cpp`
  (a stop), now `indeterminate-unsigned-char-initialization.cpp` (exit 0); the erroneous uses that ended in erroneous behavior
  (`unsigned char d = c;` and the others) had no test. `Formal/IndetValue.lean`; `Formal/DynCast.lean`'s `dynCast_copyInit` and
  `Formal/AllocCall.lean`'s `whyNot_allocCall` restated. Catalogue: `constexpr-unsigned-char-indeterminate-use` (Clang and GCC, 8
  probes), `constexpr-unsigned-char-indeterminate-member-copy` (Clang, 3 probes), `constexpr-trivial-copy-indeterminate-member` (GCC, 2
  probes), `constexpr-union-copy-indeterminate` (GCC). docs/UNCLEAR.md: [basic.indet]/2 with [basic.fundamental]/7 (`char`), with [stmt.return]/2 (the return statement),
  [class.copy.ctor]/15 (CWG2264); the partly reused subobject's entry rechecked (revision 121c).
- S68's remaining stops (S73, MODEL.md 9.1, 9.4 and 14, DESIGN.md component 7 and step 5). Commit 1, behaviour-preserving (snapshot
  unchanged): `TExpr.decay` carries its operand's array type (C++ `TK::Decay`'s `value`), every walker ignoring it. Commit 2: the machine
  checks [conv.array]/1 (CWG3067) against the object a glvalue designates (`decayAt`; a glvalue of type `int[2]` designating an `int`
  gave a pointer into an array of one element, a bug since the first commit, `ub-array-to-pointer-not-similar.cpp`); at the start of an
  allocation function call's storage (`decayStart`): holding no object, the choice for the array type, the maximal array of it, the result
  the first element of its first element (`decayChoose`); holding objects, the one of a similar type among the objects at the start a
  pointer can point to (`startObjs`: the object, those pointer-interconvertible with one of these, an array's first element, transitively;
  it begins with S68's lists, `startObjs_find_old`, and is now searched by `resolveAt0`, `fromVoid`, `startForArith` and `implicitRevise`
  too), else S71's revision, S68's `implicitAround` or S71's `classAround` where their array is of that type; a placed scalar's or class
  object's decay was a false undefined report before (S68 to S72's default path, a one-element array). An implicitly created array
  records the elements the operations needed (`Alloc.need`, C++ the same, `markNeed` in `ptrAdd` and `derefPtr`); where an access, pointer
  arithmetic (`arithNone`) or a decay at the start finds no object of its type and no revision applies, undefined where `kEmpty` holds
  (MODEL.md 9.4's S73 [I]: the objects at one address are nested, [intro.object]/10, so the object the earlier operations used, with the
  array of `need` of them, and one of the new type must be in one chain of objects at offset 0, `startChain`; character types, empty and
  dynamic classes give no answer), else a stop naming why (`reviseCase`: after arithmetic, or a class or array chosen first). Arithmetic
  from the start through the type of a placed object's first member is arithmetic on that member (before, `inCallStorage`'s stop). Bug
  fixed (since S68): the object a placement new-expression created anew after a reuse became an implicitly created array's element on
  arithmetic (`implicitAround` and `inCallStorage` now require `Alloc.reuses` none; `ub-implicit-object-reused-arithmetic.cpp`, exit 0
  before). Another type, or an offset, in the storage of S71's array or of its placed first element: S69's regions with the call's
  allocation as root (`placeBase`), the array in its family (`rootFamily`), its own first element left out (`familyPaths`); the array's
  elements not overlapped stop as S69's partly reused subobjects. [D]s rejected: a revision after arithmetic by reading old element
  pointers at each use (they carry the old bound, and held locations would need it at every consumer), a revision of a class chosen
  first in place (a member function call's object location is evaluated before arguments that may revise). No event, read or schema
  field. Behaviour: the snapshot of both tools on every program and probe is unchanged but `later-implicit-object-decay.cpp` (a stop, now
  `implicit-object-decay.cpp`, rewritten with an alias of the array type: the subset has no declarator of a pointer to an array; exit 0)
  and `later-implicit-object-revision-after-arithmetic.cpp` (a stop, now `ub-implicit-object-revision-after-arithmetic.cpp`, undefined).
  Tests: 11 run (`implicit-object-decay`, `-decay-chosen`, `-revised`, `-array-of-arrays`, `-placed-scalar`, `-placed-class`, `-reused`,
  `implicit-object-revision-array-member`, `implicit-object-placement-class-other-type`, `-offset`, `-later-element`; Clang 21.1.8 and GCC
  16.2.0 agree at -O0 and -O2 with no sanitizer report), 10 ub-, 3 later- (`later-implicit-object-revision-after-arithmetic-array`,
  `-revision-class`, `-placement-class-element-not-reused`). `Formal/ImplicitRest.lean` (`kids_decay`, `seq_decay`, `decayAt_old`,
  `decayAt_dead`, `decayAt_not_similar`, `run_bind_ok`, `decayChoose_first`, `typeAt_nil`, `down_head`, `interconvertible_root`,
  `interconvertible_array_root`, `interconvertible_first`, `startObjs_array`, `startObjs_any`, `startObjs_find_old_array`,
  `startObjs_find_old`, `startObjs_find_revise`, `kEmpty_related`, `arithNone_undefined`, `markNeed_explicit`, `inCallStorage_reused`,
  `placeBase_none`, `familyPaths_none`, `killRegion_size`, `foldl_killRegion_size`, `killRegion_self`, `killOne_around`);
  `Formal/RefGlv.lean`'s `derefPtr_refLoc` (with `derefNeed`) and `derefPtr_live` restated, and for commit 1 `Formal/ConstMono.lean`,
  `RefTemp.lean`, `ParamExt.lean`, `FoldVirtual.lean`; `constInit_mono`, `Formal/Angelic.lean` and every other proof hold unchanged. No
  compiler deviation found. docs/UNCLEAR.md: new, [conv.array]/1 with [intro.object]/13, /14 (does the conversion take part in the
  choice?); updated, [intro.object]/14's subobject entry (an element of an element), [basic.life]/2's partly reused subobject (S71's
  array; the CWG list rechecked, revision 121c, no new issue).
- Storage reuse over base class subobjects and bit-fields, placement new into a base class subobject, and the decay at a
  non-allocating call's region (S74, MODEL.md 9.1, 9.4 and 14, DESIGN.md component 7 and step 5). The storage walks (`overlapObjs`,
  `exactObjs`, both tools) reach each object as a `Part` (C++ `WalkPart`): `obj` (its type's size), `base` (its class's non-virtual size,
  `ClassLayout.dsize`, zero for an empty class; a class's virtual base slots skipped, a most derived object's virtual base class
  subobjects once at their canonical paths and offsets) or `bits sh w` (the bytes the bit-field's bits are in; `sh` from the new
  `ClassLayout.bitShifts`, C++ `Layouts::memberShifts`, `shiftStep` beside `fieldStep`); kids by `classKids`, `unionKid`, `exactKids`;
  before S74 a class with base classes or bit-fields was an error of both walks (a stop). `exactObjs` never yields a base class
  subobject or a bit-field ([intro.object]/2, /7, [class.bit]/3). A placement argument pointing to a base class subobject, single object
  or array, is a region of the derived object's storage (`regionWanted` = the pure `regionWantedAt`, `placePath`, `baseLast`; before,
  `placeAt`'s stop, kept for the constant mode's [expr.const.core]/2.20.2.1): the new complete object ends the derived object and every
  object it overlaps, a derived member in the base's tail padding included; [basic.life]/7's `new (this) D2` example runs.
  `dynCastPtr`, `typeidClass` and `checkVirtual` check `endedCase` before reading a record of the dynamic type ([basic.life]/7, /8; a bug
  since S69 for `dynamic_cast` and `typeid` of an object a reuse ended, which read the old record, both tools); `endedWithin` gives the
  destroyed object's own entry first (block exit cites [basic.life]/11 for a non-trivial destructor). The decay at a non-allocating
  call's region (`decayStart` = `viewDecay` then S73's `decayStartAt`; before, a stop): the empty set by the objects
  pointer-interconvertible with the argument's ([expr.static.cast]/12; not an array's first element), the argument the start of an
  allocation function call's storage that storage's choice, otherwise `viewChoose`'s for the array type (the maximal array of it,
  S73's case (b) on the region), undefined where no object of the type fits, can be created or is aligned there. [I]s (docs/UNCLEAR.md):
  a zero-size base class subobject occupies no byte, so no reuse ends it (its containing object partly reused, accesses to it stop);
  a base class subobject does not occupy its tail padding. Bug of the C++ tool found and fixed: `viewTarget` searched the objects
  pointer-interconvertible with the argument's going down only (`interconvertibleAll`). No event, read or schema field. Every
  earlier outcome, message, layout and log of both tools is unchanged but those of `later-storage-reuse-base-class.cpp` and
  `later-placement-new-base-subobject.cpp` (stops; now `ub-storage-reuse-base-class-block-exit.cpp` and
  `ub-placement-new-base-subobject-trivial-block-exit.cpp`, undefined at block exit by S61's [I]; their run forms `storage-reuse-base-class.cpp`,
  `placement-new-base-subobject.cpp`). Tests: 21 run, 22 ub-, 4 later-. `Formal/ReuseBases.lean` (`overlapObjs_plain`, `exactObjs_plain`
  against S69's walks copied, `exactObjs_extends`, `exactObjs_base`, `classKids_plain`, `classKids_paths`, `exactKids_paths`,
  `partSize_obj`, `partSize_bits`, `partSize_empty_base`, `regionWantedAt_old`, `regionWantedAt_base`, `viewDecay_noView`,
  `decayStart_noView` and their list lemmas); `Formal/StorageReuse.lean`'s `overlapObjs_ended`, `overlapObjs_disjoint`,
  `exactObjs_outside` restated with `Part`; `constInit_mono`, `Formal/Angelic.lean` and every other proof hold unchanged. Catalogue:
  probe 2 of `constexpr-placement-new-base-subobject` (Clang and GCC, an empty base). docs/UNCLEAR.md: new, [basic.life]/2 with
  [intro.object]/8 (zero-size base class subobjects) and with [class.derived.general]/5 (tail padding); updated, the partly reused
  subobject (probe 9, CWG list rechecked: revision 121c; CWG2676, CWG234 related) and [conv.array]/1's entry (probe 3).
- A `dynamic_cast` to the operand's own class or a base class checked by [basic.life]/7, /8, and objects in the storage of array
  new-expressions of unsigned char (S75, MODEL.md 9.1, 9.2, 9.4 and 14, DESIGN.md components 1 and 7 and step 5). Step 1 (its own
  commit, snapshot unchanged): a cast of [expr.dynamic.cast]/3, /4 is `TExpr.dynCheck cls glv p` (C++ `TK::DynCheck`) around its
  operand, the prvalue pointer or the address of the lvalue operand (`.refGlv (.dynCheck d true (.addr e))`), the implicit
  conversion applied on top as before (`convertStd`, `bindRefWith`), every walker treating it as the operand (`kids`, the sequencing
  step, `constPtr`, `constPath`, `whyNot`, `numberExt`, `odrUses`, `extendRoots`, `reachedExtends`, `foldExtends`; considered: a field
  on `TExpr.dynCast`). Step 2: the machine's check (`dynOperand` with the pure `dynLife`; C++ `Machine::dynOperand`): the null
  pointer value passes; otherwise an object of the class within its lifetime or under construction or destruction, else undefined
  with the rule: released storage, no object of the class ([expr.dynamic.cast]/7: past the end, another type), a construction not
  begun, an inactive union member, an ended lifetime (destructor and pseudo-destructor calls, reuses, `Alloc.vacant`, the
  construction states); [class.cdtor]/6 and [class.base.init]/18 for the innermost object under construction, as `dynCastPtr`; at
  the start of storage an allocation function call returned holding no object implicit object creation's choice for the class
  (`startPtrAs`; undefined for a class that is not an implicit-lifetime class; MODEL.md 9.4's S75 [I]); nothing during the program's
  constant initializations (`State.constPhase`). [I]s (docs/UNCLEAR.md): /7 (CWG2861) applies to every dynamic_cast, the annex's
  `dynamic_cast<B*>(bs+1)`; `typeid` of a non-polymorphic glvalue outside its lifetime is defined (an unevaluated operand,
  [expr.typeid]/5; unchanged); [expr.const.core]/2's constexpr-unknown bullet is for casts whose result depends on the dynamic type
  (the pure evaluators read the node as its operand). The constant mode meets an object outside its lifetime as the undefined
  operation (catalogue `constexpr-dynamic-cast-same-class-outside-lifetime`, Clang and GCC accept). Step 3: an array
  new-expression's array starts at the allocation function's result plus the policy's array cookie (`Alloc.cookie`, recorded at the
  allocation; `storageBaseAlign`: `Alloc.storageAlign`, or its gcd with the cookie), which for arrays of char and unsigned char meets
  [expr.new]'s guarantee (`draftCharArrayAlign`, `Formal/CastLife.lean`'s `draftCharArrayAlign_dvd`, `alignCase_draft`: for every
  object with fundamental alignment that fits, the policy's verdict is the draft's); `fromVoid` uses it for such arrays; placement
  new-expressions there are S69's regions, an array of unsigned char providing storage, an array of char not ([intro.object]/3,
  CWG2489), and [I] (docs/UNCLEAR.md) an array delete expression of an array of unsigned char (or of an array whose elements are
  within their lifetimes) whose elements' storage the created objects reuse is defined (`deleteArrayReuse`), of an array of char after
  a placement S69's [basic.life]/7. Step 4: S70's non-allocating calls in an array new-expression's array of unsigned char and in the
  array of unsigned char a placement new-expression created at the start of an allocation function call's storage (`callUCharArray`,
  `viewArrayBad`; before, stops); `new unsigned char[n]()`'s zero bytes stay S70's object-representation stop. No event, read or
  schema field. Behaviour: every earlier outcome, message, layout and log of both tools is unchanged (snapshot compared after each
  step): no earlier test had a same-class dynamic_cast of an object outside its lifetime or an array new-expression's array of
  unsigned char used as storage. Bugs found and fixed: the S74 item (a dynamic_cast to the operand's own class or a base class
  never checked, `ub-dynamic-cast-*.cpp` exited 0 before). Tests: 4 run, 11 ub- for step 2; 9 run, 4 ub-, 1 unspecified-, 1
  later- for steps 3 and 4. `Formal/CastLife.lean` (`kids_dynCheck`, `seq_dynCheck`, `constPtr_dynCheck`, `constPath_dynCheck`,
  `whyNot_dynCheck`, `dynOperand_null`, `dynLife_ok`, `stateOf_nil`, `endedCase_nil`, `storageBaseAlign_old`,
  `storageBaseAlign_noCookie`, `pow2Floor_pos`, `pow2Floor_le`, `pow2Floor_pow`, `pow2Floor_ge`, `draftCharArrayAlign_dvd`,
  `alignCase_ge`, `alignCase_draft`, `viewArrayBad_old`); `Formal/DynCast.lean`'s `dynCast_upcast`, `dynCast_same` and
  `Formal/AggRef.lean`'s, `Formal/ParamExt.lean`'s case numbers restated; `constInit_mono`, `Formal/Angelic.lean` and every other
  proof hold unchanged. Catalogue: `constexpr-dynamic-cast-same-class-outside-lifetime` (Clang and GCC, 3 probes). docs/UNCLEAR.md:
  new, [expr.dynamic.cast]/3, /4, /7 (the reach of /7), [basic.life]/8 with [expr.typeid]/5 (typeid of an unevaluated operand),
  [expr.const.core]/2 (the constexpr-unknown bullet for /3, /4), [basic.life]/7 with [expr.delete]/2 (an array delete expression
  after a reuse of its elements' storage); updated, the partly reused subobject (CWG list rechecked: revision 121c).
- Non-allocating calls at base class subobjects, beside placed objects and over bytes with values (S76, MODEL.md 9.1, 9.4 and 14,
  DESIGN.md component 7 and step 5). Definitions S69 placed after `viewChoose` (the storage walks, `endOverlapping`, `reusedAlloc`,
  `stateOf`, `endedCase`, `viewNope`) moved before it, unchanged. `nonAllocAt` takes a pointer argument to a base class subobject,
  virtual ones included (the region S70's: the size argument's bytes at its address, tail padding among them), and into storage an
  allocation function call returned holding objects (but S71's and S73's arrays around an object of class type, `Alloc.around`,
  `aroundOf`); S70's two stops gone. The empty set (`viewTarget`) needs the object it designates within its lifetime (`viewLife`:
  `endedCase`, `Alloc.vacant`, unions' active members, construction states; a subobject of a partly reused object stops), at the start
  of such storage S68's reading by each use's type (`startObjs`). Bug found and fixed, both tools (since S70): an object a
  pseudo-destructor or explicit destructor call had ended was the empty set's, so `int x = 1; x.~I(); int* q = static_cast<int*>(operator
  new(sizeof(int), &x)); *q = 3; return x - 3;` was called undefined, where the int created in `x`'s storage, which `x` is transparently
  replaceable by ([basic.life]/9, /10), makes it defined (exit 0, as Clang and GCC; `operator-new-non-allocating-after-pseudo-destructor.cpp`,
  `-member.cpp`). The choice (`viewChoose`, C++ the same) is made in the region of the storage root whatever objects are there: the arrays
  of unsigned char within their lifetime the first object fits in provide storage ([intro.object]/3; the innermost bounds the maximal
  array; S70's conditions on it kept, but elements a reuse ended, `Alloc.reused`, no longer stop) and keep their lifetimes with the
  objects they are within ([intro.object]/4); every other object within its lifetime the created objects overlap ends its own
  ([basic.life]/2, S69's `endOverlapping`, `Alloc.partly`; one elsewhere in the array untouched); [basic.life]/12's const complete
  objects undefined; an object of the type with exactly the first object's storage (S69's `exactObjs`, a complete object or a subobject
  whose containing object is within its lifetime, within its lifetime or not) is what the created object becomes or transparently
  replaces ([intro.object]/2, [basic.life]/9, /10: S62's reuse at its place, `reusedAlloc`, the result pointing to it, old pointers and
  names referring to it); otherwise the maximal array is the view's region allocation, as S70's. Stops: an object the maximal array would
  end beyond its first element that is no element of the array providing storage (a set of fewer objects keeps it,
  `later-operator-new-non-allocating-beyond-first-element.cpp`), unions among the objects ending or as the exact object
  (`later-operator-new-non-allocating-union-member.cpp`), two exact objects or one with room for more, constructions under way, the
  alignment depending on the root's address. [I] (docs/UNCLEAR.md, not decided) the values of objects created over bytes with values
  ([intro.object]/13 silent, [obj.lifetime]/5 gives `start_lifetime_as`'s): their cells are marked (`Alloc.repr` within `Alloc.indet`,
  C++ `Cell::repr`; `bytesState`: S70's all-indeterminate and all-erroneous cases from the live scalars over every byte, otherwise the
  mark), a read of one stops (`readAt`, `readCarry`, a class copy; `reprStop`, build order step 4), a write ends the mark (`writeRepr` in
  `storeVal` and `reusedAlloc`; C++ every write replaces the cell). No event, read or schema field. Behaviour: the snapshot of both tools
  on every earlier program and probe is unchanged but the five `later-operator-new-non-allocating-*` programs this step decides:
  `-decay-outside-unsigned-char` (a stop) is `operator-new-non-allocating-decay-outside-unsigned-char.cpp`, exit 0;
  `-subobject-other-type` (a stop) is `ub-operator-new-non-allocating-subobject-other-type-block-exit.cpp`, undefined at block exit
  (S61's [I]; its run form `operator-new-non-allocating-subobject-other-type.cpp`, exit 0); `-other-type`, `-zero-bytes` and
  `-array-new-value-init` stop at the read now (their messages changed). Tests: 16 run (`operator-new-non-allocating-base-subobject`,
  `-virtual-base-subobject`, `-base-subobject-standard-layout`, `-array-region-elsewhere`, `-array-region-same-object`,
  `-array-region-indeterminate`, `-array-region-replace`, `-write-first`, `-array-new-value-init-write-first`, `-class-member-write-first`,
  `-call-storage-object`, `-call-storage-implicit-array`, `-after-pseudo-destructor`, `-after-pseudo-destructor-member`,
  `-subobject-other-type` and the lifted `-decay-outside-unsigned-char`; Clang 21.1.8 and GCC 16.2.0 agree at -O0 and -O2 with no
  sanitizer report), 6 ub- (5 new and the moved one), 1 unspecified-, 3 later-. `Formal/ViewRest.lean` (`writeRepr_nil`, `writeRepr_clears`, `writeRepr_keeps`,
  `reprCell_nil`, `reprCell_not_indet`, `reprCell_spec`, `reusedAlloc_repr_range`, `bytesState_nil`, `bytesState_lt`, `isBitFieldAt_nil`,
  `viewLife_fresh`, `overlap_disjoint`, `viewChoose_noView`); `Formal/TypeAccess.lean`'s `nonAllocAt_start`, `viewChoose_none` and
  `Formal/CastLife.lean`'s `viewArrayBad_old` hold unchanged, and so do `constInit_mono`, `Formal/Angelic.lean` and every other proof.
  No compiler deviation found. docs/UNCLEAR.md: new, [intro.object]/13 with [obj.lifetime] and [basic.indet]/1 (the values of objects
  created over bytes with values); updated, [intro.object]/14 with [new.delete.placement]/2 (a base class subobject's region and its
  tail padding, probe 4) and the partly reused subobject (CWG list rechecked: revision 121c).
- Alignment-specifiers, and a past-the-end argument of non-allocating calls (S77, MODEL.md 9.1, 10 and 14, DESIGN.md components 1,
  7 and 9 and step 5). Step 1 (its own commit): `nonAllocAt` takes a pointer argument past the end of an object (`nonAllocPath`,
  `nonAllocRest`; before, a stop): the region is S70's at the address it represents ([basic.compound]/3), the empty set never chosen (it
  points to no object, `viewTarget`), so the object of the type exactly over the next member or element becomes the created object
  (S69's past-the-end [I] extended, MODEL.md 9.1's S77 [I], docs/UNCLEAR.md's [intro.object]/2 entry with probes 3 and 4); beyond the
  complete object a stop as before. Steps 2 to 5: an attribute-specifier-seq made only of alignment-specifiers in both parsers
  (`Parse.alignSpecs`, `alignsAt`, `skipAligns`; C++ the same), `alignas ( nofun-type-id )` recorded as the expression `alignof (
  nofun-type-id )` ([dcl.align]/3; `int()` no nofun-type-id, [dcl.name]/1), at the start of a simple-declaration or member-declaration
  ([dcl.pre]/4, [class.mem.general]/18; `withAligns`, `leadNone`), after a declarator-id ([dcl.meaning.general]/1; `declaratorA`,
  `declaratorAN`), after a class-key in a class-head and in `class-key attribute-specifier-seq identifier ;` ([class.pre]/2,
  [dcl.type.elab]/2; `startsClassDef.classHeadShape`, `isClassFwd.fwdShape`), recorded on `VarDecl.aligns`, `MemberDecl.aligns`,
  `ClassDef.aligns`, `Stmt.classFwd` and the new `TopDecl.classFwd` (only with specifiers), no event, read or schema field; ill-formed
  with the rule in the message after a decl-specifier, a ptr-operator or an array declarator, on a function, a typedef-name (an
  alias-declaration's too), an enumeration, a bit-field, a parameter or a handler's variable ([dcl.align]/1), without declarators, on
  another kind of declaration and on an elaborated-type-specifier of another form ([dcl.type.elab]/3); `[[ ]]`, an ellipsis, a
  condition-declaration, a member class's non-defining declaration and a reference (CWG3024) stop. Semantic analysis
  (`Env.alignOfSpecs`, `alignNotWeaker`, `alignVar`, `alignFwd`, `alignStaticRedecl`; C++ the same): /2 (an integral constant
  expression, an alignment value: a power of two up to the policy's 2^28, `maxAlignment`, DESIGN.md component 1), /3, /4 (the
  strictest nonzero), /5 (variables, members, classes), /6 for a class's declarations against its definition in both orders
  (`Env.fwdAligns`, `ClassInfo.alignSpec`) and a static data member's declaration in its class against its definition outside it
  (`StaticInfo.aligned`, `.align`); [I] `alignas(0)` alone counts as no alignment-specifier (docs/UNCLEAR.md), [I] two non-defining
  declarations are compared only through the definition (the letter of /6, CWG2223). Layout (`Types.lean`, the top of `sema.cpp`): a
  member aligned to the larger of its type's and its specifiers' alignment (`Field.align`), a class's specifiers raising its alignment
  and nvalign but not dsize or nvsize (`classAlign`), every form checked against Clang 21 and GCC 16 (`alignas-layout.cpp`). The
  machine: a variable's storage aligned to its declared alignment (`Program.objAligns`, `Alloc.declAlign`, `storageBaseAlign`), so
  `alignas(int) unsigned char buf[4]; new (buf) int(3)` runs and a misaligned placement in such a buffer is undefined. A new-expression
  or delete-expression of a type with new-extended alignment stops (`newExtendedNew`, `newExtendedDelete`; [expr.new]/20,
  [expr.delete]/9: before S77 no type of the subset had one, now the unaligned functions would be selected), but a new-placement of
  one pointer argument. Behaviour: the snapshot of both tools on every earlier program and probe is unchanged but
  `later-alignas.cpp` (a stop), now `alignas-class.cpp`, exit 1. `Formal/AlignSpec.lean` (`fieldStep_noAlign`, `shiftStep_noAlign`,
  `nvPart_noAlign`, `classLayout_noAlign`, `unionLayout_noAlign`, `skipAligns_none`, `alignsAt_none`, `alignSpecs_none`,
  `startsClassDef_old`, `isClassFwd_old`, `startsUnnamedBase_old`, `isAliasDecl_old`, `withAligns_nil`, `leadNone_nil`,
  `alignSpecs_alignas_cons`, `alignsAt_nil_same`, `alignOfSpecs_nil`, `alignFwd_nil`, `alignVar_none`) and `Formal/ViewRest.lean`
  (`nonAllocPath_some`, `nonAllocTail_s76`, `viewTarget_past`) prove the cheap properties; `Formal/Classes.lean`'s `fieldStep_offset`,
  `fieldStep_aligned`, `fieldStep_bit` and `Formal/CastLife.lean`'s `storageBaseAlign_old` restated; `constInit_mono` and every other
  proof hold unchanged. Catalogue: `alignas-type-appertainment`, `alignas-entity-not-allowed`, `alignas-redeclaration`,
  `alignas-elaborated-type-specifier`, `alignas-without-declarator`, `alignas-less-strict` (GCC), `alignas-member-without-declarator`
  (Clang and GCC), `alignas-class-head-strictest` (GCC), `alignas-function-type-expression` (Clang). docs/UNCLEAR.md: new,
  [dcl.align]/1, /5 (references, CWG3024), /4 with /6 (`alignas(0)`), /6 (two non-defining declarations, CWG2223); updated, the
  [intro.object]/2 past-the-end entry, the S76 values entry and the partly reused subobject (CWG list rechecked: revision 121c).
- New-expressions and delete-expressions of types with new-extended alignment (S78, MODEL.md 3, 9.1 and 14, DESIGN.md components 1 and
  7 and step 5). Probe first (step 1): `B* pb = new (operator new(sizeof(D), std::align_val_t(32))) D; delete pb;` for `struct alignas(32)
  D : B` and a virtual destructor in `B` was called undefined by both tools (S77's machine used the static type's unaligned deallocation
  function, [new.delete.single]/11), where [expr.delete]/8 and [class.dtor]/15 call the one selected at D's virtual destructor, the
  aligned one: a bug of S77, fixed below. Semantic analysis: [expr.new]/20's argument lists and two resolutions (`Env.selectAllocNew`
  over `Env.allocResolve`, S65's resolution returning `none` where no function is viable; C++ `selectAllocNew`, `allocResolve`): the
  size, for an allocated type (an array's element type) with new-extended alignment ([basic.align]/3: beyond 16, `newExtended`) its
  alignment, then the new-placement's arguments; if no function is viable, again with the alignment argument removed (new-extended) or
  added after the size (otherwise; it never selects one of <new>'s functions where the first list selected none, but is run). The
  alignment argument is synthesized as the literal of its value (`alignArgLit`; [D] MODEL 3: the tree has no enumeration literal,
  nothing reads its type, overload resolution gets the candidates' `std::align_val_t`, `alignValTy`, `alignArgR`), so `new S` selects
  `operator new(std::size_t, std::align_val_t)`, `new (std::nothrow) S` the aligned nothrow form, `new (buf) S` S62's non-allocating
  form by the second list, `new (std::align_val_t(64)) S` the aligned form with 64 by the second list, and the array forms likewise;
  without <new> the implicit declarations of [basic.stc.dynamic.general]/2 by shape, the aligned one `none` with the synthesized
  argument (its note: well-formed although nothing declares `std::align_val_t`; docs/UNCLEAR.md). [expr.delete]/9's preference: the
  deallocation functions are a `Dealloc` on the nodes (`TExpr.newObj`, `.deleteObj`, `.newArray`, `.deleteArray`; the `FunId`, `none`
  for an implicit declaration, and the alignment argument /10 passes; C++ `Dealloc`, in `value2`'s spare bits and
  `NewArr::deallocAlign`), selected by `Env.usualDeallocWith` (functions with a `std::align_val_t` parameter preferred for new-extended
  alignment, then S63's and S64's size rules; `Env.usualDealloc` now takes the type), so a delete selects `operator delete(void*,
  std::size_t, std::align_val_t)`, an array delete `operator delete[](void*, std::size_t, std::align_val_t)` for a class with a
  non-trivial destructor and otherwise the policy's `operator delete[](void*, std::align_val_t)` (as Clang and GCC call
  `_ZdaPvSt11align_val_t`); the exception path of a non-placement form the normal lookup's (/29), of a nothrow form the matching
  placement one (/30, unchanged). Each class with a virtual destructor gets, at its closing brace, the function `delete this` would
  select ([class.dtor]/15; `ClassInfo.vdealloc`, `Program.vdeallocs`, in the constant mode's snapshot too, `Env.vdeallocs`; C++
  `ClassInfo::vdeallocFn`, `vdeallocAlign`, `Program::vdeallocs`). The stops `newExtendedNew`, `newExtendedDelete` (C++
  `kNewExtendedNew`, `kNewExtendedDelete`) are gone. The machine: the aligned forms allocate as S65's (`Alloc.align` the synthesized
  argument, so `storageBaseAlign` gives the storage the type's alignment); the array cookie of elements with new-extended alignment
  and a non-trivial destructor is S67's `max(sizeof(std::size_t), alignof(T))`, as probed in Clang's and GCC's binaries (DESIGN.md
  component 1); a delete-expression and a new-expression's exception path check [new.delete.single]/11's and [new.delete.array]/10's
  alignment precondition by the recorded argument against the storage's (`deallocAlignWhy`, S65's messages kept for a function
  without one), a delete through a virtual destructor reading the most derived object's class's entry. The constant mode is the
  machine's: such new-expressions and delete-expressions within a constant evaluation are S63's and S64's (a leak, a mismatched form
  ill-formed). [I] (docs/UNCLEAR.md's [expr.new]/29, /30 entry, CWG2592, CWG2812) S65's reading (b) extended: the exception path of
  `new (std::align_val_t(64)) S` for an `S` aligned to 32 passes 32, undefined (Clang and GCC pass 64). [I] (docs/UNCLEAR.md) "the
  type" of /9 is the static type, the class of `*this` at a virtual destructor. No event, read or schema field. Behaviour: the
  snapshot of both tools on every earlier program and probe is unchanged but the three `later-alignas-new-extended*.cpp` programs (now
  `new-extended-alignment.cpp`, `-delete-after-placement.cpp`, `-array-nothrow.cpp`, exit 0). Tests: 16 run (`new-extended-alignment*.cpp`,
  `constexpr-new-extended-alignment*.cpp`; Clang 21.1.8 and GCC 16.2.0 agree at -O0 and -O2 with no sanitizer report), 4 ub-, 2 ill-.
  `Formal/NewExtended.lean` (`selectAlloc_resolve`, `selectAllocNew_old`, `selectAllocNew_first`, `selectAllocNew_second`,
  `selectAllocNew_added`, `alignArg_old`, `alignArg_ext`, `usualDeallocWith_align`, `usualDeallocWith_shape`, `usualDeallocWith_none`,
  `usualDealloc_old`, `usualDealloc_none`, `usualDealloc_ext`, `usualDeallocArray_old`, `deallocAlignWhy_old`, `deallocAlignWhy_same`)
  proves the cheap properties; `Formal/NewDelete.lean`'s `usualDealloc_params` and `Formal/NewArray.lean`'s `usualDeallocArray_params`
  restated for types without new-extended alignment, the node lemmas of `Formal/NothrowNew.lean`, `Formal/NewDelete.lean`,
  `Formal/NewArray.lean`, `Formal/ArrayPlacement.lean` for `Dealloc`; `constInit_mono` and every other proof hold unchanged.
  Catalogue: `constexpr-implicit-virtual-destructor` (Clang, 2 probes). docs/UNCLEAR.md: new, [basic.stc.dynamic.general]/2 with
  [expr.new]/20 (the alignment argument's type without <new>), [expr.delete]/9 ("the type"); updated, [expr.new]/29, /30 (probes 4 and
  5: the compilers pass the new-placement's alignment, and call the unsized aligned function on a plain exception path; CWG2812), the
  [dcl.align]/1, /5 entry (CWG3024 still open), the two not-decided reuse and values entries (CWG list rechecked: revision 121c).
- Conditions that declare variables and the init-statements of selection statements (S79, MODEL.md 2.1, 9.1 and 14, DESIGN.md
  component 7 and steps 3 and 5). Probe first: both tools called `for (int i = 0; int k = 3 - i; ++i) s += k;` ill-formed ("expected
  '('"), the for-condition parsed as an expression only, a bug since the first commits (`cond-decl-step1-for.cpp`, exit 6 as with Clang
  21.1.8 and GCC 16.2.0); `if`, `while` and `switch` with a declaration and the init-statements stopped. Parsing (both parsers): the
  condition of `if`, `while`, `switch` and `for` a `Cond` (`Cond.expr`, or `Cond.decl` with the `VarDecl` and an id-expression naming the
  decision variable, whose lookup set is its event; C++ `Stmt::cdecl` a Decl statement, `Stmt::init`), chosen by shape ([stmt.pre]/7:
  `condDeclFollows` over S47's `declSpecShape` and the new `condDeclarators`, names only as type names or not, never by trying an
  expression), so `if (S(x) = S{2})` declares `x`; `if` and `switch` take an init-statement (`initFollows`, `selInit`: an
  expression-statement, `;` included, a simple-declaration or an alias-declaration, [stmt.pre]/1). `condDeclaration`: the
  alignment-specifiers, a decl-specifier-seq of type-specifiers and `constexpr` (/8), no class or enumeration defined (/4), one
  declarator specifying no function or array (/4), its `decl` event at its locus ([basic.scope.pdecl]/1), a brace-or-equal-initializer
  (/1), each else ill-formed with the rule; `auto`, a structured binding, `[[ ]]` and an array type through a typedef-name stop. [D]
  (MODEL 2.1) the statement's own block scope is entered only with an init-statement or a condition-declaration (`ownScope`), its
  substatements then guarded ([basic.scope.block]/2, `subG`, `enterGuarded`), so every earlier log is unchanged. Semantic analysis
  (`Env.condDecl`, `Env.condValue`; C++ `condOf`, `subG`, `switchStmt`): the decision variable a block variable (`local(event)`)
  declared by `elabVars` (copy- or direct-list-initialization, `dtorCheck`, a reference's temporaries extended and owned by it, a
  constexpr one usable in constant expressions in its scope), counted for [stmt.dcl]/2 (`Env.initSinceSwitch`: a jump into the
  substatement ill-formed); its value contextually converted to bool ([stmt.pre]/6, the rule in the message where it is not, a class
  needing a conversion function) or [stmt.switch]/2's; conflicts with `Env.guardMsg` ("of the init-statement or the condition"). [D]
  (MODEL 9.1) `if` and `switch` with them are the block of the equivalence ([stmt.if]/3, [stmt.switch]/7), the variable destroyed when
  the statement ends; `while` and `for` carry the declaration's statements (`TStmt.whileS ds c b`, `TStmt.forS i ds c e b`; C++
  `TStmt::dFrom`, `dN`), run by `loopDecl` in a scope of each iteration, the variable destroyed after the substatement and the
  expression ([stmt.for]/1: `for (; const int& r = S{i}.v; ++i)` destroys the `S` after `++i`, as Clang and GCC), when the condition
  yields false, on `break`, `continue`, `return` and an exception; the seek path of a switch meeting a label inside such a loop or past
  a declaration whose initialization is not vacuous is an internal error (`execSeq`'s `passed`). Every walker of statements sees the
  loops' lists (`TStmt.calls`, `exprs`, `odrUses`, `numberExt`, the sequencing step; C++ `stmtRefCasts`, `stmtTypeidUses`, `stmtOdrUses`,
  `seqStmt`, `stmtCalls`). The constant mode is the machine's (`static_assert(f(3) == 6)` for `while (int k = n--)`). [I] (MODEL 14,
  docs/UNCLEAR.md) a condition-declaration's leading attribute-specifier-seq appertains to the decision variable ([dcl.pre]/4 says so of
  simple-declarations only), so [dcl.align]/1 to /5 and the storage alignment apply (`alignas-condition.cpp`, S77's stop lifted). And
  (S77's other stop lifted) the alignment-specifiers of a member class's declaration `class-key attribute-specifier-seq identifier ;`
  (`ClassDef.fwds`, C++ `ClassFwdD`; checked at their place by S77's `Env.alignFwd`, `Env.classFwds`: [dcl.align]/6 against the definition
  in its class or outside it; `alignas-member-class-declaration.cpp`, was `later-`). Bug of earlier steps found and fixed there (both tools):
  [class.mem.general]/8 was not checked for member class declarations, so `struct T { struct U { }; struct U; };` and two declarations
  before the definition were accepted (`memberClassTwice`; catalogue `member-class-redeclaration`: GCC accepts, Clang warns). No
  event, read or schema field. Behaviour: the snapshot of both tools on every earlier program and probe is unchanged but the five
  `later-` programs lifted (`later-if-decl.cpp`, `-while-decl`, `-if-init`, `-switch-init`, `-alignas-condition`, now
  `cond-decl-if-int.cpp`, `cond-decl-while-int.cpp`, `if-init-decl.cpp`, `switch-init-decl.cpp`, `alignas-condition.cpp`) and the message of
  `ill-enum-udecl-condition.cpp` (now [stmt.pre]/1's, before "expected an expression"), and `later-alignas-member-class-declaration.cpp`
  (now `alignas-member-class-declaration.cpp`). Tests: 19 run (the 6 lifted included), 26 ill-, 3 later-
  (`later-cond-decl-auto.cpp`, `-structured-binding`, `-attribute`); Clang and GCC agree at -O0 and -O2 with no sanitizer report.
  `Formal/CondDecl.lean` (`declSpecShape_other`, `condDeclFollows_other`, `condDeclFollows_ident`, `condition_old` against S78's
  `condition` copied, `initFollows_close`, `condValue_expr`, `condDecl_spec`, `nonVacuous_cond`, `elabStmt_if_old`, `elabStmt_while_old`,
  `elabStmt_if_init`, `exec_whileS_nil`, `exec_forS_nil`, `loopDecl_succ`); `constInit_mono` and every other proof hold unchanged.
  Catalogue: `constexpr-while-condition-variable-destruction` (Clang's constant evaluator omits the last destruction),
  `member-class-redeclaration` (Clang and GCC), probes 4 of `alignas-less-strict`, 5 of `alignas-type-appertainment` and 7, 8 of
  `alignas-redeclaration` (GCC). docs/UNCLEAR.md: new, [dcl.pre]/4 with [stmt.pre]/1 (the
  appertainment), [stmt.pre]/4 (an array type through a typedef-name); rechecked, CWG3024 and the two not-decided entries (revision 121c).
- Object representations of scalar objects through `char` and `unsigned char`, and the values of objects created over bytes with
  values (S80, MODEL.md 9.1, 9.4, 10 and 14, DESIGN.md components 1, 7 and 9 and step 4). Step 2, behaviour-preserving (its own commit):
  the pure module `formal/Cxx/Sema/Repr.lean`, mirrored by `src/lang/repr.h` (`Byte`: a value, indeterminate, erroneous, opaque;
  `Scalar`; `reprBasic`; `encode`, `sizeof` bytes of a cell by the policy's encodings; `decode`, [bit.cast]/2's rule; `regionBytes`;
  `byteValue`) and the policy entries (DESIGN.md component 1: the byte order little-endian, `Target.littleEndian`; integers' base-2
  representation modulo 2^N, an enumeration's underlying type's; `bool` unsigned char's, false 0 and true 1; floating-point encodings;
  pointers, pointers to members, `std::nullptr_t`, records of the dynamic type, bit-fields and padding opaque), checked for x86-64 Linux
  and arm64 Darwin from clang's target descriptions. [D] (MODEL.md 9.1) no byte-level cells: bytes computed from the cells on demand
  (considered: an array of bytes per allocation, deferred with step 4). Reads (`reprWanted`, `reprRead`, `byteAt`, `cellScalar`;
  `checkAccess`'s `write`): a glvalue of type `char` or `unsigned char` designating an object of a class, array or scalar type other than a
  narrow character type reads byte 0 of its object representation, also at the start of storage an allocation function call returned
  (`resolveAt0`); [conv.lval]/3.4's congruence (CWG2901) for integer and enumeration objects, which the little-endian policy meets
  (`encode_byte0`, `byteValue_congruent`), and [I] byte 0 for floating-point, `bool`, class and array objects, where congruence gives
  nothing (docs/UNCLEAR.md); an indeterminate byte carried as S72's `Val.unset` where marked, undefined otherwise and through `char`
  always; an opaque byte a stop naming it. [I] Writes stop (`reprWriteStop`): [expr.assign]/2's congruence replaces the whole value
  where Clang and GCC replace byte 0. [I] An element of an array of unsigned char providing storage ends its lifetime when an object it
  provides storage for reuses its storage ([basic.life]/2, [intro.object]/3, /4), so its read is S69's undefined access (S69 stopped).
  [I] (S76's not-decided entry, now decided: reading (a), [obj.lifetime]/5's bit_cast values) implicit object creation by a call of a
  non-allocating form gives the created objects of scalar types the values of the region's bytes before the creation (`regionLeaves`,
  `createdCells`, `applyCreated`, `decodesAt` in `viewChoose`; C++ `regionBytesOf`, `createdCell`), a `bool` over a byte other than 0
  and 1 undefined when read ([conv.lval]/3.3, `invalidBool`, also in `copyCells`); opaque bytes, objects of class types and the storage
  of an object whose lifetime ended (not decided, docs/UNCLEAR.md: GCC 16 at -O2 reads 0) keep S76's mark and stop (`reprStop`, its
  message rewritten). The constant mode unchanged (`ill-constexpr-repr-read.cpp`). No event, read or schema field. Behaviour: the
  snapshot of both tools on every earlier program and probe is unchanged but the nine `later-` programs this slice decides:
  `later-type-access-int-as-unsigned-char.cpp`, `-int-as-char`, `-bool-as-unsigned-char`, `later-implicit-object-representation.cpp`,
  `later-operator-new-non-allocating-other-type.cpp`, `-zero-bytes`, `-array-new-value-init` (stops; now run, renamed without
  `later-`), `later-storage-reuse-unsigned-char-representation.cpp` (now `ub-storage-reuse-unsigned-char-representation.cpp`),
  `later-operator-new-non-allocating-after-pseudo-destructor-read.cpp` (its stop's message). No bug of earlier steps was found. Tests: 18
  run (`repr-read-*.cpp`, `operator-new-non-allocating-float-over-int`, `-int-over-double`, `-int-over-shorts`, `-int-over-static-array`,
  `-bool-over-byte`, `-array-of-ints-over-bytes`; Clang 21.1.8 and GCC 16.2.0 agree at -O0 and -O2 with no sanitizer report), 2 ub-, 1
  ill-, 5 later- (`later-repr-write-int`, `-read-pointer`, `-read-bit-field`, `-read-padding`, `-arithmetic-into-int`), with the 8
  lifted. `Formal/ObjRepr.lean` (`encode_length`, `bytesNat_natBytes`, `decode_encode_unsigned`, `_signed`, `_bool`, `_float`,
  `encode_byte0`, `byteValue_congruent`, `decode_opaque`, `decodesAt_indet`, `_err`, `_class`, `createdCells_val`, `_opaque`,
  `_invalid`, `invalidBool_other`, `reprWanted_not_char`, `reprWanted_scalar`, `typeAccess_s79`) proves the cheap properties;
  `constInit_mono` and every other proof hold unchanged. No compiler deviation found. docs/UNCLEAR.md: new, [conv.lval]/3 with
  [expr.assign]/2 (char access), [basic.life]/2 with [intro.object]/3, /4 (elements of an array providing storage), the storage of an
  ended object; S76's values entry decided; [expr.add]/6, [intro.object]/14's region entry, [stmt.pre]/4, CWG3024 and the partly reused
  subobject rechecked (revision 121c, issues up to CWG3270).
- The bytes of bit-fields and padding, and objects of class types created over bytes with values (S81, MODEL.md 9.1, 9.4, 10 and 14,
  DESIGN.md components 1, 7 and 9 and step 4). Probe first: Clang 21.1.8 and GCC 16.2.0 binaries read byte 0 of every bit-field form
  little-endian from the least significant bit (static `B b{5}` 5, `C {a:3, b:5}` 77, an unnamed bit-field's bits zero, a signed one's
  -1 as 7), zero for `B b{}`, `B b = B();` and `new B()`, GCC -O0 the stack's bits for an automatic `B b{5}` (205); both kijun tools
  stopped on each, none called ill-formed or undefined. Step 2, behaviour-preserving (its own commit): `Repr.Bit`, `Repr.Pad`, `bitsState`
  ([basic.indet]/1's rule: an indeterminate bit makes the value indeterminate, else a bit not known not known, else an erroneous bit
  erroneous), `ofBits`, `fieldBits`/`decodeField`, `Leaf.field`, `leafBit`, `regionBytesP`, `regionBits` (C++ `repr.h`), and the policy
  entry of [class.bit]/1 (DESIGN.md components 1 and 9): a bit-field from bit `ClassLayout.bitShifts` of its first byte, from the least
  significant bit, little-endian across bytes, confirmed from the x86-64 psABI ("allocated from right to left"), AAPCS64 (K(F) from the
  least significant bit) and clang's code for both targets. The padding state ([D], MODEL.md 9.1): `Alloc.pad` (zero for static storage
  duration, erroneous for automatic variables, parameters and handlers' variables, indeterminate for new-expressions' and allocation
  function calls' storage, not known otherwise) and `Alloc.pads`, the ranges changed since (C++ `Alloc::pad`, `Machine::padEntries`;
  `padKnown`, `padAt`, `setPads`, `padMaybeZero`), known only while no object of the allocation ended its lifetime and for no region or view;
  zero where a value-initialization zero-initializes, which semantic analysis now marks as the first step of its `build` (`([], .zero ty)`,
  `zeroInitMarked`; every log and snapshot unchanged), `trickPad`'s for the machine's zero-initialization before an aggregate
  initialization (an aggregate's padding as it was, a value-initialized non-aggregate's zero; `ClassLayout.aggregate`), not known after a
  union's active member changes or ends, a copy of a class value with a union (the union's copy copies its object representation), a
  placement new-expression's reuse and the machine's other zero steps outside zero storage. Reads (`byteAt`, C++ the same): a byte of a
  bit-field or of padding (an empty class's, a union's beyond its active member or without one) from the bit-fields' cells and the padding
  state; S72's carrying, S80's messages. `Repr.decode` follows [basic.indet]/1's rule over bytes (before, a mix was opaque). Created objects
  ([I], MODEL.md 9.4: reading (a), the contents of the storage, padding and bit-field bits of the old objects included): scalars over
  padding get its state (an `int` over a static `S { char a; int b; }`'s `a` and padding 1, over an automatic one erroneous), objects of
  class types each scalar subobject's value (`createdObjCells`, `scalarParts`, `partDecoded`; C++ `createdOf`, `createdParts`), a bool
  member over 2 undefined when read, their own padding not known ([D]). [I]s (docs/UNCLEAR.md): a constant-initialized static object's
  padding is zero ([basic.start.static]/2 zero-initializes only without constant initialization; [basic.indet]/1's note); initializing
  members leaves padding its initial value; `B b{}` (aggregate initialization) leaves it, `B b = B();` zeroes it; a mixed byte by
  [basic.indet]/1's rule; a trivial memberwise copy leaves the destination's padding (GCC -O0 copies it); padding in reused storage not
  decided (a stop). The constant mode unchanged (`ill-constexpr-repr-read-bit-field.cpp`). No event, read or schema field. Behaviour: the
  snapshot of both tools on every earlier program and probe is unchanged but the two `later-` programs lifted
  (`later-repr-read-bit-field.cpp`, now `eb-repr-read-bit-field-automatic.cpp`; `later-repr-read-padding.cpp`, now
  `eb-operator-new-non-allocating-int-over-padding-automatic.cpp`). No bug of earlier steps was found. Tests: 19 run (`repr-read-bit-field*.cpp`,
  `repr-read-empty-*.cpp`, `repr-read-union-no-active-member.cpp`, `operator-new-non-allocating-class-over-int`, `-class-padding-over-int`,
  `-bit-fields-over-bytes`, `-int-over-padding`, `-uchar-over-padding`; Clang and GCC agree at -O0 and -O2 with no sanitizer report), 4
  eb-, 3 ub-, 1 ill-, 2 later- (`later-repr-read-padding-reused-storage.cpp`, `later-operator-new-non-allocating-class-over-ended-storage.cpp`).
  `Formal/PadBits.lean` (`bitsNat_lowBits`, `decodeField_fieldBits_unsigned`, `_signed`, `_bool`, `bitsState_indet`, `ofBits_indet`,
  `ofBits_err`, `pad_zero_bit`, `regionBytesP_old`, `leafBit_field_iff`, `padAt_obtained`, `padAt_static`, `padAt_latest`, `padAt_unknown`,
  `zeroInitMarked_valueInit`, `itemPaths_marks`, `leafOf_plain`, `bitFieldOf_isSome`, `cellOfDecoded_*`, `createdObjCells_part` and their
  lemmas); `Formal/ObjRepr.lean`'s `decode_vals`, `decode_opaque` (with no indeterminate byte), `decodesAt_class`, `createdCells_opaque`
  and `Formal/AllocCall.lean`'s `allocStorage_spec`, `allocStorage_noObj` restated, `decode_indet` new; `typeAccess_s79`, `constInit_mono`,
  `Formal/Angelic.lean` and every other proof hold unchanged. No compiler deviation catalogued. docs/UNCLEAR.md: new, [basic.start.static]/2
  (constant-initialized padding), [basic.indet]/1 (initialized padding), [dcl.init.list]/3 (`B b{}` against `B b = B();`), [basic.indet]/1
  with [conv.lval]/3 (mixed bytes), [obj.lifetime]/5 with [bit.cast]/2 (bits under created objects), [class.copy.assign]/12 (trivial copies
  and padding); updated, the ended-storage entry (padding in reused storage, probe 2), the char-access and created-values entries; CWG3024,
  [expr.add]/6 and the partly reused subobject rechecked (revision 121c, issues up to CWG3270, no change).
- Bit-fields wider than their type (S82, MODEL.md 9.1, 10 and 14, DESIGN.md components 1, 7 and 9 and steps 4 and 5). Probe first:
  Clang 21.1.8 and GCC 16.2.0 accept every form with `-pedantic-errors` (warnings only: Clang's `-Wbitfield-width` from `int` up, GCC's
  "width of 'S::x' exceeds its type", also for `bool b : 9` and not `bool b : 4`), and agree on every layout below 128 bits on x86-64
  Linux, with Clang's record layouts for arm64 Darwin the same; at 128 bits and more Clang for x86-64 aligns to 8 where GCC and Clang for
  arm64 Darwin take `__int128` (16); values, promotions and constant evaluation agree; after a store Clang writes zero into the extra bits,
  GCC keeps them; both kijun tools stopped on every program, none called ill-formed or undefined. Semantic analysis (both tools): the
  stop in `elabItems` gone; a width of 128 or more a stop naming the case (`Elab.wideLimit`, DESIGN.md component 1's policy limit);
  `bitPromote` counts the smaller of the width and the type's ([conv.prom]/5: "the values of the bit-field" its type's, MODEL.md 14's
  S82 [I]); `bool`'s width for [class.bit]/1 is its underlying type's, 8 ([I], docs/UNCLEAR.md); POD for the purpose of layout unchanged
  (the Itanium ABI excludes such a class, Clang and GCC do not: MODEL.md 10's S82 [D]). Layout (`Types.lean`'s `fieldStep`,
  `shiftStep`, `wideAlign`, `unionLayout`, the top of `sema.cpp`): the ABI's case `sizeof(T)*8 < n`, at the next offset aligned for T'
  (the largest of `long long`, `long`, `int`, `short`, `signed char` of at most the width in bits), the class's alignment T''s, named or
  unnamed, a union's member likewise; a wide bit-field stays in its run for memory locations. Values (`bitValue`, C++
  `Layouts::bitValue`): reduced at the smaller of the width and the type's width (`Layouts.valueWidth`, `fieldTypeBits`), for the
  machine's stores and constant evaluation's `bitVals`. Bytes (`Repr.leafBit` gives the value bits only; `createdObjCells.partDecoded`
  decodes a created one from its value bits; C++ `repr.h`, `createdParts`): the extra bits are padding bits with the allocation's padding
  state (S81's [D]); [I] (MODEL.md 9.1's S82 [I], docs/UNCLEAR.md) after a store to one, or a copy of a class with one, the machine does not
  know them (`storeVal`, `hasWideField`) and a read of a byte holding them stops (`byteAt`'s reason names it). The constant mode unchanged
  (`ill-constexpr-repr-read-bit-field-wide.cpp`). No event, read or schema field. Behaviour: the snapshot of both tools on every earlier
  program and probe is unchanged (no earlier test had a wide bit-field). No bug of earlier steps was found. Tests: 7 run
  (`bit-field-wide-layout`, `-values`, `-constexpr`, `-union`, `-repr-value-bits`, `-repr-extra-bits`,
  `operator-new-non-allocating-wide-bit-field-over-ints`; Clang and GCC agree at -O0 and -O2 with no sanitizer report), 1 eb-, 1 ub-, 1
  ill-, 2 later- (`later-bit-field-wide-128.cpp`, `later-bit-field-wide-repr-extra-bits-after-store.cpp`). `Formal/WideBits.lean`
  (`fieldStep_narrow`, `shiftStep_narrow`, `bitsStep_same` against S81's steps copied, `foldl_fieldStep_narrow`,
  `foldl_shiftStep_narrow`, `fieldStep_wide`, `shiftStep_wide`, `classLayout_pod`, `valueWidth_narrow`, `valueWidth_wide`,
  `bitValue_wide_unsigned`, `bitValue_wide_signed`, `decodeField_wide_unsigned`, `decodeField_wide_signed`, `leafBit_extra`,
  `bitPromote_narrow` against S81's copied, `bitPromote_wide_int`) proves the cheap properties; `Formal/BitConst.lean`'s `bitValue_moved`,
  `bitValue_unsigned`, `bitValue_signed` restated through `bitValue_min`, `Formal/AlignSpec.lean`'s `*_noAlign` and
  `Formal/Classes.lean`'s `fieldStep_bit` for widths at most the type's size, `Formal/PadBits.lean`'s `leafBit_field_iff` for the value
  bits; `constInit_mono`, `Formal/Angelic.lean`, `typeAccess_s79` and every other proof hold unchanged. Hygiene (its own commit):
  `termCopy` copies `Alloc.pads` only where the source's padding state is known. No compiler deviation catalogued. docs/UNCLEAR.md: new,
  [class.bit]/1 with [basic.fundamental]/10 (`bool`'s width), [class.bit]/1 with [basic.types.general]/2 (the extra bits after a store),
  [conv.prom]/5 (the values of a wide bit-field); rechecked (revision 121c, issues up to CWG3270, no change): the ended-storage and
  partly reused entries, CWG3024, [expr.add]/6 (CWG1701) and [expr.assign]/2 (P1839).
- The padding of value-initialized objects (S83, MODEL.md 9.1, 9.4 and 14, DESIGN.md components 1 and 7 and steps 4 and 5). Step 1,
  probes first, found three bugs, fixed in both tools in a commit of their own: a mem-initializer `m()` of an array member zeroed the
  array and initialized no element of class type by its constructor or default member initializers, since the first commit
  ([class.base.init]/7, [dcl.init.general]/8: each element value-initialized; `Env.valueInitSub`, C++ `Sema::valueInitSub`: `struct S { int
  x; S() { x = 5; } };` read 0 for 5, and a polymorphic element's virtual call was called undefined); the reference stopped
  ("internal: a step of construction outside an initialization") on a default member initializer `A a{};` of an aggregate with a member of
  a class with a user-provided default constructor, since S65 (S65's mark `TExpr.uninit` wrapped as an expression in
  `dmiInits.memberDefault`; the marks kept as they are, both tools); and since S81 the folded form of an initialization (`Env.foldObject`,
  a constant mode's result) was taken for an aggregate initialization by the padding state, so `constexpr E e = g();` for `constexpr E g()
  { return E(); }` read an erroneous byte (a false report) and `constexpr W w;` for `W { E e; constexpr W() {} }` a zero one where it is
  erroneous: a folded form now begins with the new mark `TExpr.padding false` (C++ `TK::Padding` unset), its padding zero where it was zero,
  else not known (a stop). Step 2, behaviour-preserving (its own commit, the snapshot unchanged): every zero-initialization the draft
  performs as a value-initialization's is marked beside its zero step, `TExpr.padding true` at its path (`Elab.markZero`, C++ `markZero`):
  `T()`'s `build` (`.valueInit`), a mem-initializer `m()` of a class, a base class subobject or an array, and `{}` of a class that is not an
  aggregate with a default constructor that is not user-provided (`initBraced` direct, `dmiInits` copied from `{}`); `wholeInit` (C++
  `wholeIn`) takes no mark for an initialization as a whole (the first snapshot caught `Hidden h{}` not zeroed). Step 3: the machine reads
  a mark as a step (`padMark`, C++ `Machine::padMark`: zero over the object's bytes, a base class subobject's non-virtual part; S81's
  `zeroInitMarked` and the fold's `foldMarked` gone); every unmarked zero step is `trickPad`'s (an aggregate's or a class's padding as it
  was, a union's `padMaybeZero`; `trickPad` lost its items and its zeroing of a class that is not an aggregate, which the marks say now);
  `padMaybeZero` remains for a union in `trickPad`, `setActive`'s `init`, `endActive`'s `fold` and the fold's mark. [I]s: none new; S81's
  [I]s apply to the new forms (`m{}` of an aggregate and an array new-expression's later elements from `{}` leave the padding; default
  initialization and a user-provided default constructor too); a union's padding bits are its bytes beyond its active member
  (docs/UNCLEAR.md's new [dcl.init.general]/5, [basic.types.general]/4 entry; Clang and GCC zero them). Steps 4 and 5 (a created class's
  own padding, the narrower message of S82's after-store stop) were not done: first in Next. No event, read or schema field. Every earlier
  outcome, message, layout and log of both tools is unchanged (snapshot compared after each step). Tests: 6 run and 2 later- with the fixes;
  11 run (`repr-read-padding-meminit-value-init`, `-value-init-dynamic`, `-base-value-init`, `-virtual-base-value-init`, `-base-defaulted`,
  `-union-value-init`, `-array-value-init`, `-aggregate-user-member`, `-braced-non-aggregate`, `repr-read-padding-aggregate-element-non-aggregate`,
  `-dmi-braced-non-aggregate`; Clang 21.1.8 and GCC 16.2.0 agree at -O0 and -O2, no sanitizer report), 4 eb-, 2 ub-, 3 later-
  (`later-operator-new-non-allocating-class-padding-over-zero-byte`, `-over-padding`, `-over-nonzero-byte`). `Formal/PadZero.lean` (`unmarkPad`,
  `markZero_unmark`, `markZero_cases`, `markZero_zero`, `markZero_scalar`, `wholeInit_padding`, `valueInitSub_scalar`, `foldObject_marked`,
  `setPads_spec`, `padMark_zero`, `padMark_zero_padAt`, `trickPad_zero_fuel`, `trickPad_scalar`) proves the cheap properties;
  `Formal/PadBits.lean`'s `zeroInitMarked_valueInit` (for `markZero`), `Formal/ConstDyn.lean`'s `foldObject_nondyn`,
  `Formal/ConstCtor.lean`'s `foldObject_build` and `Formal/Construction.lean`'s `memberDefault_dmi` restated; `constInit_mono`,
  `Formal/Angelic.lean`, `typeAccess_s79` and every other proof hold unchanged. No compiler deviation found. docs/UNCLEAR.md: new,
  [dcl.init.general]/5 with [basic.types.general]/4 (a union's padding bits); updated, [basic.indet]/1's initialized padding, [dcl.init.list]/3's
  `B b{}` (the mem-initializer and array new-expression forms, its heading's paragraphs corrected to [dcl.init.aggr]/6 and
  [dcl.init.general]/8), [obj.lifetime]/5 (the created class's padding, probed), S82's extra bits; rechecked (revision 121c, issues up to
  CWG3270, no change): the ended-storage and partly reused entries, CWG3024, [expr.add]/6 (CWG1701) and [expr.assign]/2 (P1839).
- The padding of objects created over bytes, and S82's after-store stop named (S84, MODEL.md 9.1, 9.4 and 14, DESIGN.md components 1
  and 7 and step 4). Step 1, probes first, found a bug, fixed in both tools in commits of their own: a pointer converted from `void*`
  pointed to a member of a union that was not active, at the start of storage an allocation function returned (since S68, S70) and
  after any conversion from `void*` (since it entered the subset), so a read through `unsigned char` or `char` of the object
  representation of a class or union whose union member is not active was called undefined ([basic.life]/8); [expr.static.cast]/12's
  "object b" is now only one within the active member of every union on its path (`Eval.activeAlong`, C++ `Machine::activeAlong`, in
  `resolveAt0`'s and `fromVoid`'s finds; [I] docs/UNCLEAR.md's [expr.static.cast]/12 entry, GCC's constant evaluator taking the
  member). Step 2, behaviour-preserving (its own commit, the snapshot unchanged): a region allocation has a padding state of its own, by
  its own offsets, not known when made (`padKnown` no longer excludes `Alloc.region`; its comment says which exclusions remain and why),
  read by `byteAt`, and a byte's padding state is read from the allocation of the storage root's family that holds it
  (`familyPadAt`, C++ `Machine::familyPadAt`: the newest live region allocation holding it whose state is known, else the root's
  `padAt`), in `viewChoose` and `createdParts`. Steps 3 to 5: each byte with a padding bit of an object of a class type a
  non-allocating call creates (`valueBits`: no scalar subobject's value representation holds it: padding, a union's bytes, no member of
  which is active, an empty member's byte, a wide bit-field's extra bits) takes the state of the storage's bits at its padding
  positions before the creation (`createdPads`, `padOfBits`, `coalescePads`; C++ `createdPadsOf`; both branches of `viewChoose`): by
  [basic.indet]/1's order, else their values, per bit within a byte a bit-field partly holds ([I] MODEL.md 9.4's S84, reading (a)
  extended to padding bits: [obj.lifetime]/5's "The object representation of a is the contents of the storage prior to the call", not
  [bit.cast]/3's unspecified padding; docs/UNCLEAR.md). A byte's value is a padding state (`Repr.Pad.byte v`, `Pad.ofByte`, `Pad.bit`
  taking the bit's index; C++ `repr::Pad` a struct of `PadK` and the byte; [D] MODEL.md 9.1, considered: a stop naming the case). The
  extra bits of a wide bit-field after a store or a copy of a class with one are `Repr.Pad.wideStore` (not known, as `opaque`;
  `storeVal`, C++ `wideExtras`), and a created cell over them is marked (`Alloc.reprWide`, C++ `Cell::reprWide`; `createdWide`,
  `markWide`), so `reprStop` names the case (`reprStopMsg`: "... created over the extra bits of a bit-field wider than its type after a
  store to it, which the draft gives no value (Clang writes zero bits, GCC keeps them) ..."); S82's [I] kept. No event, read or schema
  field. Behaviour: the snapshot of both tools on every earlier program and probe is unchanged but the three `later-` programs lifted
  (`later-operator-new-non-allocating-class-padding-over-zero-byte.cpp`, `-over-padding`, `-over-nonzero-byte`, now running, exit 7, 7
  and 12) and the message of `later-bit-field-wide-repr-extra-bits-after-store.cpp`. Tests: 2 run for the bug fix; 17 run
  (`operator-new-non-allocating-class-padding-*.cpp`; Clang 21.1.8 and GCC 16.2.0 agree at -O0 and -O2, no sanitizer report), 3 eb-, 2 ub-,
  3 later- (`later-operator-new-non-allocating-class-padding-over-ended-object.cpp`, `-over-pointer.cpp`,
  `later-bit-field-wide-repr-extra-bits-after-copy.cpp`). `Formal/CreatedPad.lean` (`familyPadAt_root`, `padAt_fresh`, `bit_old`,
  `bit_wideStore`, `ofByte_zero`, `ofByte_ne_zero`, `ofBits_byte`, `padOfBits_none`, `padOfBits_val`, `padOfBits_zero`, `padOfBits_err`,
  `padOfBits_indet`, `padOfBits_opaque`, `coalescePads_lt`, `coalescePads_cover`, `reprStop_kind`, `reprStopMsg_old`) proves the cheap
  properties; `Formal/PadBits.lean`'s `pad_zero_bit` restated for the bit's index; `constInit_mono`, `Formal/Angelic.lean`,
  `typeAccess_s79` and every other proof hold unchanged. No compiler deviation found beyond the catalogue's
  `constexpr-void-pointer-interconvertible-member` (GCC). docs/UNCLEAR.md: new, [obj.lifetime]/5 with [bit.cast]/3 (a created object's
  padding bits), [expr.static.cast]/12 (members of unions that are not active); updated, the [obj.lifetime]/5 entry (S84's probes, and
  [bit.cast]/2 now /3 in the tracked draft), S82's extra-bits entry (the new message), the ended-storage entry (the exact object over an
  ended one, probed: Clang and GCC read 0); rechecked (revision 121c, issues up to CWG3270, no change): the partly reused subobject,
  CWG3024, [expr.add]/6 (CWG1701), [expr.assign]/2 (P1839).
- The padding of folded forms, and the bytes of records of the dynamic type (S85, MODEL.md 9.1, 9.2 and 14, DESIGN.md components 1
  and 7 and step 4). Probes first (Clang 21.1.8, GCC 16.2.0, both tools, 29 programs: automatic constexpr objects through constexpr
  constructors, mem-initializers, calls returning `S()`, `S{{}, 2}` and a local, folded members and base class subobjects, static forms,
  unions, polymorphic classes, wide bit-fields) found no false report of the folded forms but one of S81, fixed in its own commit in both
  tools: the storage walks gave a record of the dynamic type's bytes (the first 8 of each subobject with a record of its own,
  `ClassLayout.vptr`) no leaf, so they read as padding, where DESIGN.md component 1's S80 entry makes them opaque (byte 0 of an
  automatic `P p;` of a polymorphic class called erroneous, of a static one 0 where Clang and GCC read the low byte of the virtual
  table's address, an unsigned char created over it erroneous): `Eval.recordLeaves` (C++ `Machine::recordLeaves`) in `byteAt` and
  `regionLeaves`, the stop naming the record (`later-repr-read-record-automatic.cpp`, `-static.cpp`,
  `later-operator-new-non-allocating-over-record.cpp`). Step 3a, its own commit with both tools' binaries byte-identical to the
  snapshot's: `TExpr.padding` takes a `PadStep` (`zero`, S83's `true`; `maybeZero`, S83's `false`; `fold rs`, ranges `[lo, hi)` of
  padding states by their offsets from the subobject; C++ `TK::Padding` with `flag`, `op` and `Program::padRanges`, struct `PadRange`),
  `padMark` and `setFoldPads` writing a fold's ranges. Then the boundary (MODEL.md 9.2's S85 [D]): `Eval.constEvalObj`'s result object
  begins with the padding state of the storage the folded initialization runs in (`resultPad`: zero for a variable with static storage
  duration, erroneous for an automatic one, not known for a temporary a reference extends, CWG1634, and without an object; C++ the same
  in `lang::constEvalObj`), and returns beside the constituent values the padding states the initialization set over the subobject's
  bytes (`foldedPads`: each byte a range of `Alloc.pads` holds, by `padAt`, coalesced; none in a range it did not change; `none` where
  `padKnown` fails or beyond 65536 bytes), through `Env.constObjHook`, `Env.constObjCall` (C++ `constObjCall`'s `padsKnown`, `pads`) to
  `Env.foldValue`; `Env.foldObject` writes them as the folded form's last step (`PadStep.fold`), S83's first `maybeZero` step where they
  are `none` (MODEL.md 9.1's S85 [D]); the machine's `.build` of such a list (`foldLast`; C++ `TK::Build`) runs its other steps, restores the
  allocation's padding ranges to those before the form (its own union steps and wide stores stand for no step of the initialization) and
  writes the ranges, a byte in none keeping the storage's state ([basic.indet]/1), so a folded subobject after a value-initialization's
  mark keeps its zero. `padMaybeZero` remains for a union in `trickPad`, `setActive`'s `init` and `endActive`'s `fold`, observable only
  outside such folded forms and in the `maybeZero` ones. [I] (docs/UNCLEAR.md's [dcl.constexpr]/4, [basic.indet]/1 entry) an automatic
  constexpr object's padding bits are what its initialization leaves in its storage, as for the equivalent run-time initialization; [I]
  (docs/UNCLEAR.md's [class.copy.elision]/1 entry) no copy elision in a constexpr variable's initializer, so a copy from a local leaves
  the variable's erroneous padding. `Consts`, `constInit`, `Env.storeConst`, `termCopy` and constant destruction need nothing new. No event,
  read or schema field: the snapshot of both tools on every earlier program and probe is unchanged but the two `later-` programs lifted
  (`later-repr-read-padding-folded-value-init.cpp`, now `repr-read-padding-folded-value-init.cpp`, exit 7;
  `later-repr-read-padding-folded-user-constructor.cpp`, now `eb-repr-read-padding-folded-user-constructor.cpp`). Tests: 10 run
  (`repr-read-padding-folded-*.cpp`: a call returning `S()`, a mem-initializer `e()`, a folded aggregate member and base class subobject,
  namespace scope, block statics, a static data member, a static reference's temporary, a union's `e()`; Clang and GCC agree at -O0 and
  -O2, no sanitizer report), 7 eb-, 6 later- (the three of the bug, a static reference's temporary through a user-provided constructor,
  a union whose active member changed, a folded polymorphic object). `Formal/FoldPad.lean` (`recordLeaves_nil`, `recordLeaves_nondyn`,
  `regionLeaves_nondyn`, `unmarkAll`, `unmarkAll_fold`, `unmarkAll_maybeZero`, `foldObject_fold_last`, `foldObject_same_steps`,
  `foldObject_none`, `foldLast_fold`, `foldLast_nil`, `foldLast_other`, `setFoldPads_nil`, `setFoldPads_cons`, `setFoldPads_one`,
  `padMark_fold_one`, `resultPad_static`, `resultPad_auto`, `resultPad_temp`, `resultPad_none`, `padAt_result`, `foldedPads_unknown`,
  `foldedPads_unchanged`, `foldedPads_cover`, `coalescePads_start`, `foldedPads_only`) proves the cheap properties;
  `Formal/PadZero.lean`'s `unmarkPad`, `markZero_unmark`, `wholeInit_padding`, `padMark_zero`, `foldObject_marked`, `Formal/PadBits.lean`'s
  `zeroInitMarked_valueInit`, `Formal/ConstCtor.lean`'s `foldObject_build` and `Formal/ConstDyn.lean`'s `foldObject_nondyn` restated for
  the payload; `constInit_mono`, `Formal/Angelic.lean`, `typeAccess_s79` and every other proof hold. Catalogue:
  `constexpr-value-initialization-user-member` (GCC rejects `constexpr T t = T();` for an aggregate with a member of a class with a
  user-provided constexpr default constructor). docs/UNCLEAR.md: new, [dcl.constexpr]/4 with [basic.indet]/1 (an automatic constexpr
  object's padding) and [class.copy.elision]/1 with [class.copy.ctor]/15 (a copy from a local in a constant evaluation); updated, the
  [basic.indet]/1 initialized-padding and [class.copy.assign]/12 entries; rechecked 2027-01-01 (revision 121c, issues up to CWG3270, no
  change, compilers unchanged): the ended-storage and partly reused entries, CWG3024, [expr.add]/6 (CWG1701), [expr.assign]/2 (P1839).
- Special member functions defaulted outside their class, and deleted functions that are not members (S86, MODEL.md 3, 9.2 and 14,
  DESIGN.md step 5). Step 1's bug (its own commit, both tools): a deleted-function-body with an unevaluated-string in a class, `void f()
  = delete("no");` (also of constructors, destructors and assignment operators), was called ill-formed ("expected ';'"); now
  `Parse.deleteReason` (C++ `deleteReason`), the unevaluated-string without an encoding-prefix ([lex.string.uneval]/1) and without numeric
  or conditional escape sequences (/2). Both parsers take `= default ;` and the deleted-function-body after the declarator of a
  constructor, destructor, `operator=` and other member function defined outside its class, and the deleted-function-body after a
  function that is not a member at namespace scope, by a qualified name and in a linkage-specification (`Parse.specialBody`,
  `freeSpecialBody`; S62's four stops gone): `FunDef.defaulted`, `.deleted` (C++ the same), `body := some []`, no block scope, no event,
  read or schema field; ill-formed with the rule in the message: a deleted or defaulted definition in a block ([dcl.fct.def.general]/2),
  `= default` on a function that is not a member ([dcl.fct.def.default]/1), `main` deleted ([basic.start.main]/3). Semantic analysis: the
  definition names its declaration's function (`Env.methodKey`, factored out of `elabMethod`; no new `FunId`); user-provided is the first
  declaration's, decided at the closing brace, so triviality, aggregates, implicit-lifetime, S83's marks, S65's `Env.userInit` and vacuous
  initialization are unchanged; the implicit definition at the point ([dcl.fct.def.default]/5): a default constructor and a destructor as
  user-written ones with empty bodies ([class.default.ctor]/4, [class.dtor]/13), a copy constructor and a copy assignment operator by
  `copyCtorDef` and `assignDef` (the definitions of implicitly declared ones, moved out of `elabClass` unchanged; C++ `synthCopyCtor`,
  `synthAssign`), ill-formed where deleted (`ClassInfo.outDefaultDeleted`, `outDtorDeleted`, `outCopyDeleted`, `outAssignDeleted`: the
  rules of [class.default.ctor]/2, [class.dtor]/7, [class.copy.ctor]/10, [class.copy.assign]/7 with S60's variant-member rules, computed
  at the closing brace, those for `X&` only where the class declares such a function), for /2's `const X&` where the implicit one takes
  `X&` (`copyConst`, `assignConst`), for a function that is not special (/1) and for another type (/2); `Env.defined` from its end.
  [dcl.fct.def.delete]/4: a member's deleted definition outside its class, `void f(); void f() = delete;` and `void N::f() = delete;`
  ill-formed; `FunSig.deleted` (C++ the same), decided by the first declaration, kept by redeclarations, implicitly inline; a later
  definition a redefinition ([basic.def.odr]/1); a call selecting one ill-formed ([dcl.fct.def.delete]/2, `Env.selectedOk`: through
  argument-dependent lookup, a using-declaration, a block-scope declaration, in an unevaluated operand), an overload set with one not
  selected fine. [class.dtor]/13, /14's check on a user-provided destructor's subobjects moved from the closing brace to its definition
  (`ClassInfo.dtorDestroysUnusable`). [I] (docs/UNCLEAR.md's [dcl.fct.def.default]/3, [class.dtor]/9 entry; CWG2570's note) such a
  special member is constexpr only if declared `constexpr` (Clang and GCC agree), not by [class.dtor]/9, [class.default.ctor]/4,
  [class.copy.ctor]/13; declared so, the constant mode runs it (`static_assert`, constant destruction). The machine needed nothing new.
  Every earlier outcome, message, layout and log of both tools is unchanged (no earlier test reached the stops; the snapshot compared after
  each step). Tests: 20 run (`out-default-*.cpp`, `deleted-free-*.cpp`, `deleted-reason-member.cpp`; Clang 21.1.8 and GCC 16.2.0 agree at
  -O0 and -O2, no sanitizer report), 3 eb-, 1 ub-, 41 ill-, 1 later- (`later-out-default-assign-ref-qualifier.cpp`).
  `Formal/OutDefault.lean` (`specialBody_nil`, `specialBody_other`, `freeSpecialBody_other`, `deleteReason_other`, `funDef_plain`,
  `methodKey_flags`, `methodKey_ctor`, `methodKey_dtor`, `selectedOk_deleted`, `selectedOk_plain`, `redeclared_deleted`,
  `copyCtorDef_classes`, `assignDef_classes`) proves the cheap properties; `constInit_mono` and every other proof hold. Catalogue:
  `deleted-definition-not-first-declaration` (GCC, 6 probes), `deleted-definition-block-scope` (GCC), probe 3 of
  `unevaluated-string-numeric-escape` (GCC). docs/UNCLEAR.md: new, [dcl.fct.def.default]/3 with [class.dtor]/9; rechecked 2027-01-01
  (revision 121c, issues up to CWG3270, no change, compilers unchanged): the ended-storage and partly reused entries, CWG3024,
  [expr.add]/6 (CWG1701), [expr.assign]/2 (P1839), CWG1634.
- A union's padding after its active member changes and after its aggregate initialization (S87, MODEL.md 9.1, 9.4 and 14, DESIGN.md
  component 7 and step 4). Probes first (Clang 21.1.8, GCC 16.2.0, both tools, 33 programs: aggregate initializations of unions from `{}`
  in automatic, static and dynamic storage, designators, default member initializers, anonymous union members, assignments changing the
  active member with empty members, classes with padding and bit-fields, nested unions, unions in a region allocation, constexpr forms,
  copies): every kijun outcome was a stop or right, no false report. [class.union.general]/5's creation (MODEL.md 9.4's S87 [I], reading
  (a) of [obj.lifetime]/5 extended, docs/UNCLEAR.md's new [class.union.general]/5, [obj.lifetime]/5 entry): "no initialization is
  performed", so the new member's padding bits are the storage's bits before its creation: `setActive` computes them before the switch
  (`Eval.memberPads`: S84's `createdPads` over the old member's scalar leaves and the allocation's `padAt`; C++ `memberPadsOf`, S84's
  `createdPadsOf` factored into `createdPadsLv`), then writes the old member's bytes not known (the ended-storage entry, not decided) and
  the new member's padding ranges (`switchPads`, `setPadsAll`), a byte of the union outside both members keeping its state; so `u.i = 1;
  u.e = E();` reads 1 (exit 8, as Clang and GCC). The machine's own union steps keep the padding state (MODEL.md 9.1's S87 [D]): the
  member an initialization replaces (`setActive`'s `init`), a folded form's end of the active member (`endActive`'s `fold`, `endPads`),
  and the zero step before an aggregate initialization, whose union members from `{}` ([dcl.init.aggr]/6) zero-initialize no union: S81's
  `trickPad` changed nothing else and is gone in both tools. `padMaybeZero` remains only for `PadStep.maybeZero`. So `U u{}` and `A a{}`
  for an empty first member give the letter's erroneous byte (the compilers 0), static forms zero, `new A{}` indeterminate. The constant
  mode runs the same steps, so the folded form carries the byte: `later-repr-read-padding-folded-union-active-member-changed.cpp` reads
  the old member's 1 (exit 8, GCC's), now `tests/deviations/constexpr-union-active-member-switch-padding.sem.cpp` (catalogue, Clang's
  constant evaluator gives 0, 4 probes). Not done: a union's copy ([class.copy.ctor]/16, [class.copy.assign]/13 copy the object
  representation): the class prvalue carries cells, not the source's padding, so the copy's bytes stay not known
  (`later-union-pad-copy*.cpp`, first in Next). No event, read or schema field. Every earlier outcome, message, layout and log of both tools
  is unchanged but the lifted program's (snapshot compared after each step). Tests: 14 run (`union-pad-*.cpp`; Clang and GCC agree at -O0
  and -O2, no sanitizer report), 7 eb-, 1 ub-, 4 later- (the old member's bytes beyond the new one, three copies). `Formal/UnionPad.lean`
  (`S85.trickPad`, `S85.unionFree`, `trickPad_unionFree` with `forIn_noop` and `classKids_ty`, `trickPad_zero_fuel` and `trickPad_scalar`
  moved from `PadZero.lean`, `switchPads_init`, `switchPads_not_switched`, `endPads_fold`, `endPads_not_fold`, `setPadsAll_nil`,
  `createdPads_byte`, `coalescePads_within`, `createdPads_within`, `memberPads_within`, `switchPads_outside`) proves the cheap properties;
  `constInit_mono`, `Formal/Angelic.lean`, `typeAccess_s79` and every other proof hold. docs/UNCLEAR.md: new, [class.union.general]/5 with
  [obj.lifetime]/5 (probes `tests/unclear/class-union-general-5-created-member.{1,...,5}.cpp`); updated, [dcl.init.general]/5 with
  [basic.types.general]/4 (probe 5), the ended-storage entry (probe 3, the old member's bytes), the two [obj.lifetime]/5 entries; rechecked
  2027-01-01 (revision 121c, issues up to CWG3270, no change, compilers unchanged): the partly reused entry, CWG3024, [expr.add]/6
  (CWG1701), [expr.assign]/2 (P1839), CWG1634.
- A union's padding after its copy (S88, MODEL.md 9.1 and 14, DESIGN.md component 7 and step 4). Probes first (Clang 21.1.8, GCC 16.2.0,
  both tools, 55 programs): every kijun outcome on the copies was a stop or right, but one false report, fixed in its own commit in both
  tools: an assignment of a union (or of a class with a union member) left the ends of lifetimes of objects within the destination's active
  member (`w.s.k.~I(); w = u;` then `w.s.k` called undefined, [basic.life]/8, since S61), where [class.copy.ctor]/16 and
  [class.copy.assign]/13 create every object nested within the source in the destination and begin its lifetime (`beginNested`, C++
  `beginNested`: the construction states, `Alloc.ended`, `vacant`, `reused`, `partly` and `unbegun` entries strictly below a union
  subobject of the value stored go, `belowUnion`; Clang and GCC exit 0). Step 1, behaviour-preserving (its own commit, the snapshot
  unchanged): the class prvalue carries, beside its cells, the padding states of the bytes of its outermost union subobjects
  (`Val.obj cells pads`, C++ `Val::pads`, `padFrom`, `padN` in the machine's `objPads`): `readAt`'s class branch, through which every copy
  by cells reads its source, gives each byte's `padAt` in the source's allocation, by offsets from the value's first byte, coalesced within
  each union (`unionRanges`, `unionPads`; C++ `unionRangesOf`, `unionPadsOf`), `none` beyond 65536 such bytes; the machine's zero steps give
  `none`. Step 2 (MODEL.md 9.1's S88 [D]): `storeVal`'s padding step (`storePads`) writes them at the destination's offset (`shiftPads`,
  `setPadsAll`), so the destination's unions' bytes are the source's, byte by byte (a byte's value, `wideStore`, zero, erroneous,
  indeterminate, or not known where the source's is not, `padKnown`); the class's own padding outside them keeps the destination's state
  (memberwise, [class.copy.ctor]/15, [class.copy.assign]/12, S81's [I]; before, the whole class's range not known), also for a class with
  a bit-field wider than its type, whose extra bits stay `wideStore` (S82's [I]); a value with `none` as before. So copy and move
  constructors, assignments over another active member, self-assignment (which changes nothing), by-value parameters, returned locals and
  parameters, the exception object and handlers' variables, conditionals and references, anonymous union members, arrays of unions,
  nested unions, base classes with union members and slicing, static, automatic, dynamic and region sources all run, and the constant mode
  runs the same copies, the folded form carrying the bytes (`foldedPads`, S85's boundary unchanged). Considered: the copy evaluated from
  the source's location (a node of semantic analysis; the source's state at the store, not at the read), a side channel in the state
  (unsound when evaluations come between the read and the store). [I] (docs/UNCLEAR.md's new [class.copy.ctor]/16, [class.copy.assign]/13
  entry) a copied union's bits are the source's, erroneous and indeterminate values included. No event, read or schema field. Behaviour:
  the snapshot of both tools on every earlier program and probe is unchanged but the three lifted programs (`later-union-pad-copy.cpp`,
  `-copy-member.cpp`, `-copy-no-active-member-static.cpp`, now running, exit 9, 9 and 7). Tests: 3 run (`union-copy-nested-lifetime*.cpp`) and 1
  ub- (`ub-union-copy-class-member-ended.cpp`) for the bug; 22 run (`union-pad-copy*.cpp`, `bit-field-wide-copy-own-padding.cpp`; Clang and GCC agree at
  -O0 and -O2, no sanitizer report), 2 eb-, 1 ub-, 1 later- (`later-union-pad-copy-unknown-source.cpp`, the ended-storage question).
  `Formal/UnionCopy.lean` (`S87.storePads`, `S87.storeVal`, `storePads_old`, `storeVal_old`, `storeVal_old_scalar`, `storePads_plain`, `coalescePads_state`,
  `unionPads_source`, `unionPads_cover`, `shiftPads_source`, `unionPads_unknown`, `unionPads_lt`, `setPadsAll_run`, `padAt_setPadsAll_in`,
  `padAt_setPadsAll_out`, `copy_union_byte`, `belowUnion_nil`, `belowUnion_union`, `beginNested_ended`, `beginNested_outside`, `beginNested_plain`) proves the cheap properties; `Formal/ConstMode.lean`'s
  `resultVal_obj` restated for `Val.obj`'s arity; `constInit_mono`, `Formal/Angelic.lean`, `typeAccess_s79` and every other proof hold.
  Catalogue: `constexpr-union-copy-padding` (Clang's constant evaluator gives the byte 0, 7 probes). docs/UNCLEAR.md: new,
  [class.copy.ctor]/16, [class.copy.assign]/13 with [basic.indet]/1 (`tests/unclear/class-copy-ctor-16-union-padding.{1,2}.cpp`); updated,
  [class.copy.assign]/12 (the class's own padding after a copy with a union member; its heading's [class.copy.ctor]/14 corrected to /15),
  [class.union.general]/5 (probe 4), [dcl.init.general]/5's union entry, S82's extra-bits entry, the ended-storage entry; rechecked
  2027-01-01 (revision 121c, issues up to CWG3270, no change, compilers unchanged): the partly reused entry, CWG3024, [expr.add]/6
  (CWG1701), [expr.assign]/2 (P1839), CWG1634.
- [basic.def.odr]/12 by odr-use, defaulted assignment operators with the `&` ref-qualifier, and deleted functions' messages (S89,
  MODEL.md 14, DESIGN.md step 5). Probes first (Clang 21.1.8, GCC 16.2.0, both tools, 69 programs) found false ill-formed reports: S88's
  `finish` required a definition of every function named in any function body, implicit definitions included whether or not odr-used
  (`struct M { M& operator=(const M&); }; struct S { M m; };`, through a base class and a virtual base class too), and of every
  user-provided destructor (a destructor declared and never defined: unused, through a pointer, a member of a class never used, `new
  S`, `sizeof(S{})`, `typeid(S{})`, `S f();` never called, a parameter of a function never called), and internal errors where the
  machine ran an undefined constructor (a mem-initializer's, an implicit copy constructor's, whose lists it never checked). Now the
  functions that need a definition are a closure (`finish`, `odrClosure`; C++ `Sema::finish`): the roots are what every definition
  that is not an implicit one names in its potentially evaluated expressions and conversions, called or not (`TFun.odrFns`: bodies and
  constructors' lists), the variables' initializations (`TGlobal.odrFns`), the default arguments of functions that are not members
  ([dcl.fct.default]/9) and the default member initializers ([class.mem.general]/15), and the destructors potentially invoked there
  ([class.dtor]/14, read from the tree by `TExpr.odrFns` and `TStmt.odrFns`: temporaries, automatic, static and handlers' variables,
  parameters of functions called, [expr.call]/7, the exception object, array new-expressions, delete-expressions, explicit destructor
  calls, return statements' result objects, [stmt.return]/3, and `TExpr.done` steps, which give [dcl.init.aggr]/10 and
  [class.base.init]/14), and the virtual destructors that are not pure; closed under what the implicit definitions of odr-used special
  members that are not user-provided odr-use (`Env.implicitDef`, `Env.implicitUses`: a copy constructor's or an assignment
  operator's definition, a destructor's plan). [D] considered: a set recorded per definition at `dtorCheck` (rejected: the analysis
  of an expression returns no `Env`). [I]s (docs/UNCLEAR.md): an unevaluated operand potentially invokes no destructor; a derived
  class's implicit virtual destructor odr-uses a pure virtual base destructor whether or not objects are created ([class.dtor]/12).
  Messages: "the destructor of 'S' is odr-used but not defined ([basic.def.odr]/9, /12)"; the C++ tool's end-of-translation messages
  are the reference's, at no line. [dcl.fct.def.default]/2: an assignment operator defaulted with `&`, in its class and outside it,
  keeps the qualifier in its record (`AssignInfo.refQual`), so `S{} = b` has no viable function; `&&` is ill-formed with the rule
  (catalogue `defaulted-assignment-rvalue-ref-qualifier`, Clang and GCC accept). [dcl.fct.def.delete]/2's recommended practice: the
  unevaluated-string's text (`Parse.deleteText`, as the static_assert-message's) on `FunDef`, `MethodDef`, `FunSig`, `MethodInfo`,
  `CtorInfo`, `AssignInfo`, `ClassInfo.dtorDeleteText` (C++ `delHas`, `delFrom`, `delN`), appended to every deleted-function message
  (`withReason`, `Env.defaultText`). [basic.def.odr]/1, [dcl.fct.def.delete]/4: a definition outside the class of a special member
  defaulted or deleted in the class is a redefinition (`redefinedInClass`, `CtorInfo.declared`, `AssignInfo.declared`,
  `ClassInfo.dtorDeclared`). No event, read or schema field. Behaviour: the snapshot of both tools on every earlier program and probe is
  unchanged but the C++ messages of ten ill- programs of the end-of-translation clauses and seventeen of "the default constructor for
  'x' is deleted" (now the reference's), the messages of `ill-deleted-free-call-reason.cpp` and `ill-deleted-reason-member-call.cpp`
  (the text added), and `later-out-default-assign-ref-qualifier.cpp` (now `out-default-assign-ref-qualifier.cpp`, exit 0). Tests: 15 run
  and 19 ill- for odr-use (`odr-*.cpp`, `ill-odr-*.cpp`), 9 run and 4 ill- for `&` (`default-assign-ref-qualifier*.cpp`), 12 ill- for the
  deleted functions (`ill-deleted-reason-*.cpp`, `ill-out-delete-after-default*.cpp`); Clang and GCC agree at -O0 and -O2.
  `Formal/OdrUse.lean` (`odrClosure_seen`, `odrClosure_step`, `odrClosure_roots`, `odrClosure_mono`, `dtorOf_trivial`, `dtorOf_scalar`,
  `implicitUses_user`, `calls_sub_odrFns`, `stmt_calls_sub_odrFns`, `icsObject_lref_rvalue`, `withReason_none`, `withReason_some`,
  `deleteText_string`, `deleteText_nil`); `Formal/OutDefault.lean`'s `selectedOk_deleted` restated. docs/UNCLEAR.md: new,
  [basic.def.odr]/9 (unevaluated temporaries) and [class.dtor]/12 (pure virtual destructors of unused derived classes); rechecked
  2027-01-01 (revision 121c, issues up to CWG3270, no change, compilers unchanged): the partly reused and ended-storage entries,
  CWG3024, [expr.add]/6 (CWG1701), [expr.assign]/2 (P1839), CWG1634 (MODEL.md).
- Rvalue references, slice 1 (S90, MODEL.md 4 and 14, DESIGN.md step 5). Probes first (Clang 21.1.8, GCC 16.2.0, both tools, 69
  forms): every form with `&&` stopped; two neighbouring bugs were found. Commit 1 (both tools): `typedef int& L; L& r = i;` was
  called ill-formed ("a reference to a reference"), where [dcl.ref]/7 collapses it (`Parse.refOver`, ptrOps' `spec`, carried
  through `declaratorAN` and `parenDeclarator`; catalogue `reference-to-reference-parenthesized`: Clang accepts `int& (&r)`). The type
  ([D] MODEL.md 4): `Ty.ref c t rv`, the C++ `TyKind::Ref` with `bound` 1 (`Types::isRvalueRef`), every pattern revisited, printed
  `int&&`, `rref(...)` in the log, mangled `O`; checked behaviour-preserving by the snapshot before the parsers took `&&`.
  Declarators and type-ids (both parsers): `&&` a ptr-operator (`rrefOver`: over a typedef-name's reference type the type itself),
  the four stops gone (`using R = S&&;` was "expected ';'", a bug), [except.handle]/1 by the type (through a typedef-name too),
  `new int&&` [expr.new]/1's. Semantic analysis: [dcl.init.ref]/5 by the declared type's `rv` (`bindRefOf`, `refOperand`,
  `rvalueRefBlocked`; C++ `Sema::bindRef`, `refOperand`, `rvalueRefBlocked`): /5.3's direct binding of an xvalue or class prvalue,
  /5.4's lvalue or non-compatible rvalue of a reference-related type ill-formed with the rule, a temporary otherwise, a const object
  only for a reference to const (variables, arguments, casts, members, braced lists by [dcl.init.list]/3.9, /3.10), extended by every
  form S43 and S44 extend; an xvalue designating no extendable temporary extends nothing (before, a stop); [I] an rvalue bit-field
  binds a temporary (docs/UNCLEAR.md, CWG3139). Xvalues: calls returning `T&&` (`callResult`), `static_cast` (/1, /2 for lvalues and
  xvalues, /3, /5), `const_cast` (/4: glvalues, class prvalues materialized, `constCastOperand`), `dynamic_cast` (/2: glvalues), C-style
  and functional casts; a class prvalue operand of a static_cast or dynamic_cast to an rvalue reference materialized ([basic.lval]/7);
  `&` on an xvalue names it ([expr.unary.op]/3; the message of `ill-class-xvalue-address.cpp` changed, "a prvalue" before). Overload
  resolution: every `icsRef` site passes the parameter type's `rv` ([over.ics.rank]/3.2.3 fires, an lvalue has no viable `T&&`).
  [expr.prim.id.unqual]/15: local rvalue references are move-eligible (`moveEligible`'s `rvLocal`, `Env.namesRvalueRef`). Step 5: a
  user-declared move constructor or move assignment operator stops ([class.copy.ctor]/2, [class.copy.assign]/3; `isCopyParams` and
  `isCopyParam` no longer take `X&&`); MODEL.md 14's [I] on the implicit move constructor rechecked: it gives the draft's outcome
  but for a class with a non-static data member of rvalue reference type, whose copy constructor [class.copy.ctor]/10 now deletes
  (`ClassInfo.rvRefMember`) and whose copy from an xvalue stops. The machine and constant evaluation needed nothing new. No event,
  read or schema field: only the logs of programs with `&&` changed. Behaviour: the snapshot of both tools on every earlier program
  and probe is unchanged but `later-rvalue-ref.cpp`, `later-rvalue-param.cpp`, `later-const-cast-rvalue-reference.cpp`,
  `later-dyncast-rvalue-reference.cpp` (stops, now `rvalue-ref.cpp` exit 3, `rvalue-param.cpp` exit 2,
  `const-cast-rvalue-reference.cpp` exit 0, `dyncast-rvalue-reference.cpp` exit 0), `later-move-ctor.cpp` (its stop narrowed to the
  move constructor) and the message of `ill-class-xvalue-address.cpp`. Bugs found and fixed: the two above. Tests: 21 run
  (`rvalue-ref-*.cpp`; Clang and GCC agree at -O0 and -O2), 22 ill- (`ill-rvalue-ref-*.cpp`), 2 ub-, 6 later-
  (`later-rvalue-ref-move-*.cpp`, `-member-implicit-move*.cpp`), `ref-collapse-typedef.cpp` and `ill-ref-pointer-typedef.cpp` for
  commit 1. `Formal/RvalueRef.lean` (`refOver_ref`, `refOver_other`, `rrefOver_ref`, `rrefOver_other`, `collapse_example`,
  `refOver_idem`, `rrefOver_idem`, `icsRefWith_rvalue_lvalue`, `bindRefOf_rvalue_lvalue`, `callResult_rvalue`, `callResult_lvalue`,
  `constCast_rvalue_xvalue`, `moveEligible_rvalue_local`, `moveEligible_lvalue_local`, `rvalueRule_int`, `compareScs_rvalue_better`,
  `mangle_rvalue_int`, `mangle_lvalue_int`, and against S89's copies `refOperand_lvalue`, `bindRefOf_lvalue`); restated for the
  field: `Formal/ConstAlias.lean`, `ConstValue.lean`, `ConstexprVar.lean`, `Except.lean`, `ImplicitChoice.lean`, `NothrowNew.lean`,
  `ObjRepr.lean`, `Typeid.lean`, `RefTemp.lean`'s four cast lemmas (for lvalue references), `ConstCast.lean`'s `constCast_value` (a
  third case, the materialized temporary), `MoveEligible.lean`'s `moveEligible_expr`; `constInit_mono`, `Formal/Angelic.lean`,
  `typeAccess_s79` and every other proof hold. Catalogue: `reference-to-reference-parenthesized`,
  `static-cast-rvalue-reference-bit-field` (Clang binds the bit-field itself). docs/UNCLEAR.md: new, [dcl.init.ref]/5.3, /5.4 with
  [class.bit]/3 (CWG3139); rechecked 2027-01-02 (revision 121c, issues up to CWG3270, no change, compilers unchanged): CWG3024,
  [expr.add]/6 (CWG1701), [expr.assign]/2 (P1839), the partly reused and ended-storage entries, S89's two entries, CWG1634 (MODEL.md).
- Move constructors and move assignment operators, with the implicit move constructor (S91, MODEL.md 3 and 14, DESIGN.md step 5).
  Probes first (Clang 21.1.8, GCC 16.2.0, both tools, 57 programs) found one bug of earlier steps, fixed in its own commit
  (`f73d0e9`, both tools, since S8): the memberwise copy ignored a const member's constness, so `struct M { M() {} M(M&) {} };
  struct S { const M m; S() {} }; S b = a;` ran where /7, /10 delete `S(S&)` (copyOkFor, copyCtorDef's copyElem; C++
  copyOkFor, synthCopyCtor). Step 2 (`95ba36b`, its own commit): the implicitly declared move assignment operator's parameter
  is `X&&` (`AssignInfo.param`), the schema's `Fun.method` loses `move:Bool` (MODEL.md 3's [D], options considered; make
  generate), so every log's method keys change in that key only (` move=false` gone, `params=[rref(classN)]` for the implicit
  move assignment operator), checked line by line. Then: a move constructor is a `CtorInfo` with `move` (one parameter `X&&`
  or `const X&&`, `moveCtorParams`; C++ `isMoveParams`), a move assignment operator an `AssignInfo` with `move`
  (`moveAssignParam`); `CtorInfo.defaulted`, `AssignInfo.defaulted` (implicitly declared or defaulted on the first declaration)
  give [over.match.funcs.general]/9's exclusion of a defaulted move constructor or move assignment operator defined as deleted
  (`ctorCands`, `assignCands`; C++ `ctorCand`). Both may be defaulted in the class and outside it ([dcl.fct.def.default]/1, /5;
  `ClassInfo.outMoveDeleted`, `outMoveAssignDeleted`), with the implicitly declared one's type only (/2: `S(const S&&) =
  default` ill-formed with the rule in the message; catalogue `defaulted-move-const-parameter`, Clang and GCC accept it in the
  class, 3 probes), deleted with their texts. [class.copy.ctor]/6, [class.copy.assign]/2: a class that declares a move
  constructor or move assignment operator has its implicit copy constructor and copy assignment operator defined as deleted,
  the message naming the rule (`implicitCopyCtorDeleted`, `implicitCopyAssignDeleted`; C++ `kCopyCtorMoveDeleted`,
  `kCopyAssignMoveDeleted` in `withReason`). The implicit move constructor ([class.copy.ctor]/8, /9; `implicitMoveDeclared`,
  also /4's rule for the move assignment operator, now suppressed by a user-declared move constructor): a function of the table
  after the implicit copy constructor (MODEL.md 3's [D]: logs gain `ctor cls=K params=[rref(classK)]` and the parameter
  variables of its definitions, IDs shifting, nothing else, checked over the snapshot), deleted by /10 (`moveOk`: no usable
  candidate from an xvalue, a deleted defaulted move constructor being none so the copy constructor may be selected; a
  destructor; a variant member's non-trivial selection, `selectedCtor`; not by an rvalue reference member), trivial by /12
  (`ClassInfo.trivialMove`, then `inlined`: a copy of the cells, a union's object representation with S88's padding), else
  defined memberwise from xvalues (`copyCtorDef` with `c.move`, C++ `synthCopyCtor` with `mv`), virtual bases once, odr-used
  through S89's closure unchanged. S90's stop in `copyFrom` and `ClassInfo.rvRefMember` are gone; MODEL.md 14's [I] that an
  xvalue is copied by the copy constructor is replaced by these [D]s. [D] (docs/UNCLEAR.md's new [class.copy.ctor]/10,
  [class.union.anon]/1 entry, candidate Core issue) an anonymous union member's members are the class's variant members
  ([class.mem.general]/4), so the class's move constructor and move assignment operator are deleted where the anonymous union's
  own are, not rescued by the fallback to its copy constructor (Clang and GCC agree). Other properties: `Env.literal` ignores
  move constructors ([basic.types.general]/9), implicit-lifetime counts a trivial non-deleted move constructor ([class.prop]/8;
  `implicit-object-trivial-move-only.cpp`), `Env.nontrivialCtors` a non-trivial one; aggregates, POD for layout and vacuous
  initialization needed nothing. `selectCtor`'s explanation of a call no constructor is viable for leaves out defaulted move
  constructors, so earlier messages stay. Bug found during the work and fixed before commit: S30 to S90 bound the implicit
  move assignment operator's `X&&` as a reference to const, which for a user-declared one made `a = S()`'s temporary a const
  object (`move-assign-modifies-source.cpp`); the parameter's type decides now. The machine and constant evaluation needed
  nothing: constexpr move constructors and move assignment operators run in the constant mode, where `return s;` now moves.
  Behaviour: the snapshot of both tools on every earlier program and probe is unchanged but the logs (as above) and the seven
  `later-` programs lifted (`later-move-ctor.cpp`, now `move-ctor.cpp`, exit 1; `later-rvalue-ref-move-assign.cpp`,
  `-move-ctor-const`, `-move-ctor-defaulted`, `-move-ctor-deleted`, `-member-implicit-move`, `-member-implicit-move-return`,
  renamed without `later-`, exit 0). Tests: 26 run and the 7 lifted (`move-ctor-*.cpp`, `move-assign-*.cpp`, `implicit-move-*.cpp`,
  `constexpr-move-ctor.cpp`, `move-param-return.cpp`, `implicit-object-trivial-move-only.cpp`; Clang and GCC agree at -O0 and
  -O2), 14 ill-, 1 ub-, and 3 with the bug fix. `Formal/MoveSpecial.lean` (`copyCtorParams_iff`, `moveCtorParams_iff`,
  `moveAssignParam_iff`, `copy_move_disjoint`, `implicitMoveDeclared_old` against `S90.implicitMoveAssignDeclared`,
  `implicitMoveDeclared_user`, `ctorCands_excluded`, `ctorCands_user_deleted`, `assignCands_excluded`, `mapM_ok_mem`,
  `chooseCtorOf_best_mem`, `chooseCtor_best_cand`, `chooseCtor_not_excluded`, `copyFrom_inlined`,
  `compareScs_rvalue_class_better`, `betterFunction_move_copy`); `Formal/Binding.lean`'s `ctorCands_no_inherited`,
  `assignCands_none`, `Formal/ConstexprFn.lean`'s `literal_mono` (for classes without move constructors) and
  `Formal/Entities.lean`'s `same_symm` restated; `constInit_mono`, `Formal/Angelic.lean`, `typeAccess_s79` and every other
  proof hold. docs/UNCLEAR.md: new, the anonymous union entry (`tests/unclear/class-copy-ctor-10-anonymous-union.{1,...,4}.cpp`);
  rechecked 2027-01-02 (revision 121c, issues up to CWG3270, no change, compilers unchanged): CWG3024, [expr.add]/6 (CWG1701),
  [expr.assign]/2 (P1839), CWG3139, the partly reused and ended-storage entries, S89's two entries, CWG1634 (MODEL.md).
  Then S54's found-not-fixed, which move constructors made observable (its own commit): the operand of a throw-expression that
  is an id-expression naming a local or a parameter is move-eligible where no try-block's compound-statement lies between
  the declaration and the throw-expression ([expr.prim.id.unqual]/15; `Env.throwMovable`, `Env.tryLevel`, `VarInfo.tryLevel`;
  C++ `tryLevel`, `moveEligible` shared with the return statement), so `S s; throw s;` moves where it copied
  (`move-ctor-throw-local.cpp`, `ill-throw-local-nonconst-copy.cpp`; `throwMovable_not_ident`, `throwMovable_try`); no earlier
  outcome changed.
- Pointers and references to functions, with the address of an overload set and of a deleted function (S92, MODEL.md 2.1, 4,
  9.1, 9.2 and 14, DESIGN.md step 5). Probes first (Clang 21.1.8, GCC 16.2.0, both tools, 40 programs): every form stopped, and two
  bugs of earlier steps were found: a call of `main` was accepted ([basic.start.main]/3; now ill-formed, catalogue
  `main-named-by-expression`, Clang and GCC accept it but with -pedantic-errors), and `int (h());` was called ill-formed ("expected
  ')'"; now a stop, `int (h())(int);` and `int (h())[2];` ill-formed by [dcl.fct]/16). The type (MODEL.md 4's S92 [D], its own
  commit with every snapshot unchanged): `Ty.func r ps cl` with the parameter-type-list after [dcl.fct]/5's adjustments and C
  language linkage (`cl`, [dcl.link]/1: distinct types; catalogue `function-type-language-linkage`: Clang and GCC ignore it;
  CWG1555, NAD); C++ `TyKind::Func` interning its parameters (`Types::params`) and linkage; printed `int(*)(int)`,
  `func(int;int;C)` in the log, mangled `F...E`, a C function type stopping for `typeid` (neither compiler mangles `Y`).
  Declarators and type-ids (both parsers): `( ptr-operators D ) parameters-and-qualifiers` (`ptrFnInner`, `fnSuffix`, `fnParams`;
  C++ the same), so `(*p)(int)`, `(&r)(int)`, `(&&r)(int)`, `(*const p)(int)`, `(*a[2])(int)` and nested ones in variables,
  block statics, members, parameters, handlers, typedefs and alias-declarations, and `T(*)(P)`, `T(&)(P)` in the type-ids of casts,
  `sizeof`, `alignof`, `typeid`, `alignas` and new-expressions (`ptrFnTypeIdFollows` lifting S47's stop for them); the parameters of
  such a declarator are parsed for the type only (MODEL.md 2.1's S92 [D]: no event); in a linkage-specification the function types
  have C language linkage (`State.cLink`, [I] docs/UNCLEAR.md); ill-formed with the rule: a function returning a function or an
  array ([dcl.fct]/16), a cv-qualifier-seq or ref-qualifier there ([dcl.fct]/11), a default argument ([dcl.fct.default]/3), a void
  parameter; stops: pointers to member functions, a function returning a pointer to function by a parenthesized declarator, a
  const-qualified return type, noexcept. Semantic analysis: a function lvalue is the pointer to the function in the tree
  (`TExpr.fnAddr`, MODEL.md 9.1's S92 [D]), the function-to-pointer conversion `rvalue`'s (Exact Match), `&f`, `*p`, references
  to functions bound directly ([dcl.init.ref]/5.1, /5.3.1; `refDesig`) and [over.ics.rank]/3.2.4 (`Overload.functionRule`),
  calls through pointers, function lvalues, reference and pointer members (`TExpr.callPtr`, C++ `TK::CallPtr`; as many arguments
  as parameters, [dcl.fct.default]/3), null pointer conversions, `==`/`!=`, relational comparisons (unspecified when unequal,
  [expr.rel]/5), `?:` (function lvalue conditionals too), static member functions (`Env.staticFnDesig`), [over.over] in every
  context with a target (`elabFor`, `ovlSelect`, `Env.resolveOvl`; [I] docs/UNCLEAR.md for arguments); ill-formed: a deleted
  function named (directly, by [over.over]'s selection, a static member function, a reference; S89's text), `main` named,
  arithmetic ([expr.add]/1, /2; catalogue `function-pointer-arithmetic`, GCC), `void*` from a pointer to function ([conv.ptr]/2),
  assignment to a function lvalue ([basic.lval]/10), `sizeof` of a function expression; the function odr-used (S89's closure).
  The machine: `Val.fn f` (C++ `VK::Fn`; null shared with object pointers), calls by `invoke` after the pointer ([expr.call]/8),
  the null one's undefined, thrown pointers to functions matched by `Catch` (no `void*` handler, [conv.ptr]/2). Constant
  evaluation: `CPtr.fn` (C++ `CPtr::fn`, `ConstScalar::fn`), constant initialization of namespace-scope pointers to functions,
  constexpr ones usable and compared in constant expressions, calls through them in the constant mode checked by `Env.callWhy`.
  [D] a call of the address of one function with as many arguments as parameters is the call through the pointer; otherwise it
  stops (docs/UNCLEAR.md: Clang uses default arguments, GCC rejects). No event, read or schema field: the logs change only for
  programs that stopped before. Behaviour: the snapshot of both tools on every earlier program and probe is unchanged but
  `later-func-ptr.cpp` and `later-alignof-function-pointer.cpp` (now `func-ptr-basic.cpp`, `func-ptr-alignof.cpp`, running), the
  messages of five stops that narrowed (`later-ptr-to-memfn.cpp`, `later-operator-new-address.cpp`,
  `later-mudecl-fn-member-pointer.cpp`, `later-delete-pointer-to-array.cpp`, `dcl-paren-pointer-to-array.cpp`) and their logs.
  `Formal/FuncPtr.lean` (`func_beq_iff`, `func_linkage_ne`, `rvalue_func`, `stdSteps_func_identity`, `stdSteps_func_rank`,
  `ptrCompatible_func_void`, `ovlSelected_sub`, `ovlSelected_ty`, `ovlSelected_none`, `fnDesignator_deleted`, `fnDesignator_main`,
  `fnDesignator_ok`, `overOver_deleted`, `callResult_fnref`, `constPtr_fnAddr`, `cmpPtr_fn_self`, `cmpPtr_fn_ne`, `cmpPtr_fn_null`,
  `litOfVal_fn`, `functionRule_example`, `mangle_fnptr`, `mangle_fnref`, `mangle_c_linkage`, `evalR_fnAddr`,
  `invoke_callPtr_fnAddr`) proves the cheap properties; restated: `Formal/ConstAlias.lean`'s `callResult_unqualified`,
  `Formal/RvalueRef.lean`'s `icsRefWith_rvalue_lvalue`, `callResult_rvalue`, `callResult_lvalue`, `Formal/RefTemp.lean`'s
  `bindRefWith_cast_direct`, `bindRefWith_cast_temp`, `Formal/BitConst.lean`'s `scalar_ptr_none`, and the `CPtr` cases of
  `Formal/BaseConst.lean`, `DynConst.lean`, `ConstMono.lean` (`constInit_mono` holds). docs/UNCLEAR.md: new, [over.over]/1 with
  [over.best.ics.general]/1, [over.match.call.general]/2 with [dcl.fct.default]/1, [dcl.link]/5.
- Parameters of array and function type, type aliases of function types and function type-ids (S93, MODEL.md 2.1, 4 and 14,
  DESIGN.md step 5). Step 1: the gate (`make test`, `lake build Formal`) passed on S92's `21bf7aa`. [dcl.fct]/5's adjustment is the
  parser's (MODEL.md 4's S93 [D]): `Parse.paramAdjust` (C++ the same) after a parameter's declarator in `params` and S92's
  `fnParams` takes an array declarator (`int a[2]`, `int a[]`), the parameters-and-qualifiers of a function declarator (`int
  g(int)`, `int(C)`, `int()`: [dcl.ambig.res]/1, /3, S47's shapes) or an array or function type through a typedef-name and gives
  `Ty.adjustParam` of it ("array of T" to "pointer to T" with the elements' const, a function type to a pointer to it), so the body,
  `FunSig`, the `Fun` keys (`params=[...]`), `Fun.same` (`void f(int*); void f(int a[5]) { }` one function) and the mangling
  (`Z1fPiE`) see the adjusted types; the declared array type is checked first, [dcl.array]/4 in the parser (`arrayElemWhy`:
  elements of reference, cv `void`, function type ill-formed with the rule), the zero bound in semantic analysis by the dialect
  (`Param.zeroBound`, `Elab.checkZeroBound`, C++ `checkZeroBound`; catalogue `zero-length-array` probe 5); a parameter whose
  adjusted type is a pointer to an array or whose declarator is a pointer or reference to an array stops (`paramPtrArray`); a
  handler of function type through a typedef-name is adjusted too ([except.handle]/2). Type aliases of function types
  (`Parse.fnAliasSuffix`, C++ the same): `typedef int F(int);`, `using F = int(int);` at namespace, block and class scope, `Ty.func`
  with the adjusted parameters, C's language linkage in a linkage-specification ([dcl.link]/5), `const` over one ignored
  ([dcl.fct]/12, `qualify`); `F* p`, `F& r`, `F&& r`, `static_cast<F*>(g)`, `typeid(F)`; `F f;` declares a function at namespace
  and block scope and a member function in a class (static, virtual, `const F`), its parameters unnamed and no function parameter
  scope (MODEL.md 2.1's S93 [D]), defined by a spelled definition; `F f { }` ill-formed ([dcl.fct]/19), `F g();` and `using G =
  F();` ([dcl.fct]/16), `F a[2];` ([dcl.array]/4), `static F f;` in a block ([dcl.stc]/4), `alignof(F)` ([expr.alignof]/1, new),
  `sizeof(F)` and `new F` (as before); an initializer stops (docs/UNCLEAR.md's new [dcl.fct]/19 entry), so do a function type of
  another language linkage ([dcl.link]/5's `FUNC f2`), other declarators, a virt-specifier or pure-specifier in a class, a
  condition-declaration of such a type (docs/UNCLEAR.md's [stmt.pre]/4 entry, probe 2) and a cv-qualifier-seq in the typedef.
  Function type-ids: `typeid(T(P))` (`Parse.fnTypeId` over `fnSuffix`, C++ `fnTypeId` returning 0/1/2), `FviE`, `FiilE`, `FvPiE`,
  `FvPFiiEE` checked against Clang's and GCC's `name()`; a named cast's type-id may be a function type and every cast to one, the
  cast notation's and the functional notation's through a typedef-name too, is ill-formed with its rule (`Elab.funcCastMsg`:
  [expr.static.cast]/6, [expr.dynamic.cast]/1, [expr.const.cast]/1, [expr.cast]/4); `(int(int))0` and `sizeof(int(int))` stay
  S47's (no nofun-type-id: expressions that do not parse). Parenthesized function declarators (MODEL.md 2.1's S93 [D]): where a
  declaration may declare a function (`declaratorAN`'s `fnOk`, set by the namespace-scope, block-scope and member declarations),
  the inner function declarator of `int (*h(int x))(int)`, `int (&k())(int)`, `int (h());` is the function's own, its
  parameters-and-qualifiers moved before the tokens after the outer suffix (C++ `Jump`, `takeJumps`), so the function's parameter
  scope, events and body scope are `int h(int x)`'s and the outer clause is for the type only; `int (*(*pp)(long))(int)` was S92's.
  The machine and constant evaluation needed nothing: constexpr functions with array and function parameters run in
  `static_assert`, and a namespace-scope pointer initialized by a constexpr `h()` returning a pointer to function is
  constant-initialized (`fn-return-fn-ptr-constant-init.cpp`). No event, read or schema field: every earlier outcome, message,
  layout and log of both tools is unchanged (snapshot compared) but the seven `later-` programs lifted
  (`later-typeid-function-parameters.cpp`, `later-typedef-array-parameter.cpp`, `later-function-declarator-parenthesized.cpp`,
  `later-func-returning-func-ptr.cpp`, `later-dcl-ambig-res-type-name-in-parentheses.cpp`,
  `later-dcl-ambig-res-function-type-parameter.cpp`, `later-alias-declaration-function-type.cpp`, now `fn-typeid-parameters.cpp`,
  `param-adjust-typedef-array.cpp`, `fn-declarator-parenthesized.cpp`, `fn-return-fn-ptr.cpp`,
  `dcl-ambig-res-type-name-in-parentheses.cpp`, `dcl-ambig-res-function-type-parameter.cpp`, `fn-alias-declaration.cpp`, exit 0).
  Bugs found: `int (*S::h())(int)` (a qualified declarator-id in parentheses) was called ill-formed ("expected ')'", since S92),
  now a stop; during development `F g();` was accepted before the return type's check covered function types. Tests: 38 run
  (`param-adjust-*.cpp`, `fn-alias-*.cpp`, `fn-typeid-*.cpp`, `fn-return-fn-*.cpp`; Clang 21.1.8 and GCC 16.2.0 agree at -O0 and
  -O2) and the 7 lifted, 12 ill-, 6 later-. `Formal/ParamAdjust.lean` (`adjustParam_array`, `adjustParam_func`,
  `adjustParam_other`, `adjustParam_idem`, `adjustParam_bound`, `arrayElemWhy_not_array`, `arrayElemWhy_int`, `arrayElemWhy_void`,
  `arrayElemWhy_ref`, `paramAdjust_plain`, `paramAdjust_typedef_func`, `fnAliasSuffix_func`, `qualify_old` against S92's copied,
  `same_adjusted`, `mangle_adjusted_array`, `mangle_adjusted_function`, `mangle_typeid_params`) proves the cheap properties;
  `Formal/ConstAlias.lean`'s `qualify_not_array` restated for function types (`qualify_func` new); `constInit_mono`,
  `Formal/Angelic.lean`, `typeAccess_s79` and every other proof hold. Catalogue: probe 3 of `function-type-language-linkage`
  (Clang and GCC), of `sizeof-function-type-accepted` and of `alignof-function-type` (GCC), probe 5 of `zero-length-array` (Clang
  and GCC). docs/UNCLEAR.md: new, [dcl.fct]/19 with [dcl.init.general]/1 (a function declared through a typedef-name with an
  initializer); updated, [stmt.pre]/4 (probe 2); rechecked 2027-01-02 (revision 121c, issues up to CWG3270, no change, compilers
  unchanged): CWG3024, [expr.add]/6 (CWG1701), [expr.assign]/2 (P1839), CWG3139, the partly reused and ended-storage entries,
  S89's two, S91's anonymous union entry, S92's three, CWG1634 (MODEL.md). Bug of S92 found by step 8's probe of
  [namespace.udecl]/10's full example and fixed in its own commit, both tools: [over.over]/5, "there shall remain exactly one
  selected function", was not checked where a target selects two functions of its type (`using A::f; using B::f; int (*p)(int) =
  f;`, a `static_cast<int(*)(int)>(f)`, an argument): the first was taken, and the reference and the C++ tool took different ones
  (no earlier test had the form); now ill-formed (`ovlDistinct`, `Env.overOver`, `ovlSelect`; C++ `ovlSelected`'s `many`), and
  `udecl-example-10.cpp` runs the example's `static_cast<int(*)(int)>(f)(1)`, which selects `A::f` (`B::f(int)` returning `void`
  as in the draft). `Formal/FuncPtr.lean`'s `ovlSelected_*` and `overOver_deleted` restated (`mem_ovlDistinct`,
  `mem_ovlDistinct_fold`, `overOver_many` new). Step 8, in a commit of its own: function types with a const-qualified return
  type (MODEL.md 4's S93 step 8 [D]): `Ty.func r ps cl rc` (C++ `Type::bound`), so `const int()` is not `int()`, `typeid(CI())` is
  `FKivE`, `const S (*p)()`, `typedef const int F(int);` and its declarations, references, arguments and static member functions
  run, a call through such a pointer gives a const class prvalue; `fnConstReturn` and `Elab.lean`'s `retConst` stops gone;
  `later-typedef-const-function-type.cpp` lifted (now `fn-const-return-typeid.cpp`, exit 0). Tests: 7 run (`fn-const-return-*.cpp`),
  2 ill-. Proofs: `Formal/ParamAdjust.lean`'s `mangle_const_return`, `func_const_return_ne`, `fnTy_retConst`; `Formal/FuncPtr.lean`,
  `ConstAlias.lean`, `RvalueRef.lean`, `ParamAdjust.lean` restated for the field.
  Citations corrected in a commit of their own (paragraphs counted with `para.py` in the tracked draft): a function returning a
  function or an array is [dcl.fct]/16, not /11 (the messages `functionReturnsFunction`, `functionReturnsArray`, since S92, and
  comments since the first commit); a cv-qualifier-seq or ref-qualifier of a function type [dcl.fct]/11, not /6 (`fnQualifierHere`,
  S92); a `void` parameter [dcl.fct]/3, not /2; the deletion of top-level cv-qualifiers [dcl.fct]/5, not /4 (two tests' comments).
- Next: first the rest of object representations (waiting on the draft): pointer arithmetic through `char*` and
  `unsigned char*` into an object's representation if the draft settles
  [expr.add]/6 (CWG1701; `later-repr-arithmetic-into-int.cpp`, and with it the bytes of a union beyond its active member and a padding
  byte after byte 0, which only arithmetic reaches), modifications through `char` and `unsigned char` of another type if P1839 lands
  ([expr.assign]/2; `later-repr-write-int.cpp`), the bytes of pointers (provenance, byte-level memory: `later-repr-read-pointer.cpp`,
  `later-operator-new-non-allocating-class-padding-over-pointer.cpp`), the storage of an object whose lifetime ended and padding in
  storage a placement new-expression reused if the draft gives them values
  (`later-operator-new-non-allocating-after-pseudo-destructor-read.cpp`, `later-operator-new-non-allocating-class-over-ended-storage.cpp`,
  `later-operator-new-non-allocating-class-padding-over-ended-object.cpp`, `later-repr-read-padding-reused-storage.cpp`); S82's stops: the extra bits of a
  bit-field wider than its type after a store if the draft gives them a value (`later-bit-field-wide-repr-extra-bits-after-store.cpp`,
  `-after-copy.cpp`), and widths of 128 or more (`later-bit-field-wide-128.cpp`) if a policy entry for the 128-bit T' and a 128-bit
  integer type enter the subset; the
  padding of a temporary a reference extends where no step set it, if the draft settles its storage duration (CWG1634:
  `later-repr-read-padding-folded-reference-temporary-user-constructor.cpp`); the bytes of records of the dynamic type with pointers' bytes
  (`later-repr-read-record-*.cpp`, `later-repr-read-padding-folded-polymorphic.cpp`); and, if another stop needs it, a reason on each
  not-known padding range (S84 gave one to the wide bit-field's; S87's old member's bytes beyond the new one have the generic message,
  `later-union-pad-old-member-beyond-new.cpp`, the ended-storage question); then what S93 leaves of functions:
  pointers and references to arrays in declarators and type-ids (`int (*pa)[2]`, `int (&ra)[2]`, `(int(&)[2])a`,
  `later-cstyle-cast-reference-to-array.cpp`), and with them parameters of type pointer to or reference to an array (`int a[][3]`,
  `int (&a)[2]`: `later-param-adjust-pointer-to-array.cpp`, `-reference-to-array`); a function declared through a typedef-name of
  a function type of another language linkage ([dcl.link]/5's `FUNC f2`, `later-fn-alias-linkage.cpp`: a function record with
  one linkage for its name and another for its type), with an initializer if the draft settles it (docs/UNCLEAR.md's
  [dcl.fct]/19 entry), with other declarators, and in a class with a virt-specifier or pure-specifier
  (`later-fn-alias-member-pure.cpp`); a typedef of a function type returning a pointer to function by a parenthesized declarator
  (`later-fn-alias-typedef-returning-pointer-to-function.cpp`) and a qualified declarator-id in parentheses (`int (*S::h())(int)`,
  `later-fn-qualified-declarator-in-parentheses.cpp`); a typedef of a function type with a cv-qualifier-seq or ref-qualifier
  ([dcl.fct]/11's `FIC`, with pointers to member functions); a condition-declaration of a function type through a typedef-name if
  the draft settles [stmt.pre]/4 (docs/UNCLEAR.md, probe 2; Clang and GCC reject it); the address of an allocation function (`later-operator-new-address.cpp`; the
  implicit declarations have no `FunId`, MODEL.md 3's [D]), the call of the address of an overload set if the draft settles
  default arguments there (docs/UNCLEAR.md; `later-func-ptr-address-overload-call.cpp`, the probes of the entry), and function types with a const-qualified return
  type, noexcept and reinterpret_casts between function pointer types (`later-func-ptr-reinterpret-cast.cpp`); then pointers to
  member functions (S14's list: `&D::f`, `d.operator=(x)`, `&D::operator=`, reusing S18's representation; `later-ptr-to-memfn.cpp`,
  `later-mudecl-fn-member-pointer.cpp`); then the anonymous union's implicit special members if a Core issue settles
  docs/UNCLEAR.md's [class.copy.ctor]/10 entry; then
  what of S70's stops S76 leaves: an object the maximal array would end beyond its first element and unions among the objects a creation ends
  (`later-operator-new-non-allocating-beyond-first-element.cpp`, `-union-member`), if a sound rule appears; a past-the-end argument beyond
  the complete object (`later-operator-new-non-allocating-past-end-beyond-object.cpp`); then S69's (a region beyond the complete object,
  `later-storage-reuse-beyond-object.cpp`, the draft naming no rule; the partly reused subobject, also base class subobjects,
  bit-fields and empty base class subobjects outside a reuse, `later-storage-reuse-base-not-reused.cpp`, `-bit-field-not-reused`,
  `later-placement-new-base-subobject-empty-old.cpp`, only if the draft or CWG settles it); the alignment-specifiers S77 and S79 leave as
  stops (a reference, CWG3024, `later-alignas-reference.cpp`; packs, with templates); then the predefined macros of [cpp.predefined] (`__cplusplus`,
  `__STDCPP_DEFAULT_NEW_ALIGNMENT__` and the others: neither preprocessor predefines any yet), and attributes other than
  alignment-specifiers (`[[ ... ]]`, `later-alignas-attribute.cpp`, in conditions `later-cond-decl-attribute.cpp`); then the placeholders
  and structured bindings of conditions, with `auto` and conversion functions (`later-cond-decl-auto.cpp`,
  `later-cond-decl-structured-binding.cpp`; a decision variable of class type needs a conversion function to bool, so the draft's `A`
  example of [stmt.while]/2 waits for them), and a condition-declaration of an array type through a typedef-name if the draft settles
  it (docs/UNCLEAR.md's [stmt.pre]/4 entry); then `std::launder` (`later-placement-new-launder.cpp`), with
  `std::memcpy`, `std::bit_cast` and `std::byte` (with `<cstddef>`'s operators, function templates) if the subset reaches them; then
  [expr.add]/6 for subtraction (`ptrDiff` carries no type yet); then the library's unit of `<new>` for `std::bad_array_new_length` without the header
  (`later-new-array-bad-length-without-header.cpp`), with the library units preprocessed with the program's include guards of the
  implementation's headers (DESIGN.md component 12); then S73's two rejected revisions (`later-implicit-object-revision-after-arithmetic-array.cpp`: a
  revision after arithmetic where a member of `K` remains, which needs old element pointers and held locations read as the new choice's
  subobjects; `later-implicit-object-revision-class.cpp`: a class or array chosen first, with the locations an evaluation in progress
  holds); later bounds other than literals
  (`later-new-array-later-bound-constant.cpp`), `()` for arrays of arrays (`later-new-array-value-init-multidim.cpp`) and array
  new-expressions in unevaluated operands (`later-new-array-unevaluated.cpp`); a constant destruction at termination meeting a
  pointer into a live object with dynamic storage duration (`later-new-termination-constant-destruction.cpp`); a single-object
  delete-expression of a pointer to an array type (`later-delete-pointer-to-array.cpp`) and of a pointer converted from `void*` to
  another type; a program's replacement of the
  global allocation functions and class-specific ones (`later-new-replacement.cpp`, `later-new-class-allocation-function.cpp`,
  [replacement.functions], [class.free]; with them a catalogue probe of S78's finding that Clang and GCC call the unsized
  `operator delete(void*, std::align_val_t)` on a plain new-expression's exception path, and pass a new-placement's alignment there,
  docs/UNCLEAR.md's [expr.new]/29, /30 entry), with the address of an allocation function (`later-operator-new-address.cpp`); then
  placement new-expressions into base class subobjects (`later-placement-new-base-subobject.cpp`); the placement new
  stops S62 leaves (an object under construction or destruction, a const-qualified type in a subobject's storage, past-the-end
  arguments); `~decltype(...)` in destructor names with `decltype`
  (GCC 16 rejects `u.s.~decltype(u.s)()`, Clang accepts it); then the rest of slice 4 of the constant evaluation of calls
  (DESIGN.md component 7's [D]; slices 1 to 3 are S52 to S56): the static_assert-message that is an expression
  (`later-static-assert-message-expression.cpp`), exceptions thrown and caught within an evaluation (the snapshot's exception
  tables), the other `type_info` members (`name()`, `before`, `hash_code`) once the header declares them `constexpr`, and a
  limit that makes a loop evaluating no full-expression ill-formed instead of a stop at the machine's step limit, if a policy
  entry is wanted for it; then `consteval` and immediate functions (`later-consteval.cpp`) and `std::is_constant_evaluated`;
  the host-stack check of DESIGN.md "Termination" before `--constexpr-depth` values above about 5,000 are supported. Then
  what S56 left: the still-live extended temporary of a glvalue conditional whose condition only the constant mode decides;
  the unspecified object of a non-usable reference of a class with a virtual base class, and its static_cast to a derived
  class (stops); a comparison of `type_info` addresses (S41's [I]). Then S58's open order question (a usable object found
  at termination whose destructor reads a later usable one), only if the draft settles /3's order among objects with constant
  destruction.
  Then S54's found, not fixed: [basic.def.odr]/10 for `&x` of a local in a local enumeration's enumerator and a local
  class's bit-field width or static_assert (an odr-use where `x` is not odr-usable: ill-formed, Clang diagnoses it, GCC and
  the subset accept it).
  After those, what S50 leaves: the
  dynamic types it reads as constexpr-unknown (a pointer operand `dynamic_cast<void*>(&d)` and objects reached through
  usable pointers and references, `dynUnknownVia`) if the draft settles them, and the dangling results of CWG1634 if it
  is resolved (`later-constexpr-class-temporary-dangling-order.cpp`); [class.temporary]/3's copies of trivially copyable parameters
  only if a policy entry needs them (none does); the C-style casts of CWG 2878 if it is resolved; then a const_cast of a bit-field if
  the draft settles it;
  `constexpr`/`inline` on an anonymous union if the draft settles it; `constinit`
  (`later-constinit.cpp`); variables declared directly in a linkage-specification, with the other `extern`
  declarations; array bounds other than literals (constant pointer arithmetic and static_assert would test them);
  reinterpret_cast, with its forms in C-style and functional notation (`later-reinterpret-cast.cpp`,
  `later-cast-reinterpret-*.cpp`); parenthesized aggregate initialization (`later-temp-extend-aggregate-paren.cpp`, `later-new-array-paren-init.cpp`,
  with /6's exception for its reference elements);
  then function types with
  parameters and parenthesized abstract declarators in type-ids, with const return types in function types
  (`later-typedef-const-function-type.cpp`) and array parameters (`later-typedef-array-parameter.cpp`,
  [dcl.fct]/5's adjustment), function-type parameters (`later-dcl-ambig-res-function-type-parameter.cpp`,
  `later-dcl-ambig-res-type-name-in-parentheses.cpp`), the nofun-type-ids with parenthesized declarators S47 stops on
  (`later-sizeof-member-pointer-parenthesized.cpp`, `later-alignof-function-pointer.cpp`,
  `later-cstyle-cast-reference-to-array.cpp`), type aliases of function types (`later-alias-declaration-function-type.cpp`,
  and with them `sizeof(F)` for a typedef-name of function type, which semantic analysis already rejects); the
  alias-declaration that defines a class or an enumeration (S38's [I], after `const` too) if the draft settles
  whether it gives a typedef name for linkage purposes; the forms S37 and S38 leave as stops if a sound rule
  appears (the discriminator where both compilers number alike, a local class of a constructor or destructor,
  unnamed types without external linkage, `typedef const struct { } CT;`'s name among them); then the remaining
  items of S23's list: function-try-blocks and noexcept-specifiers, with the noexcept operator and the implicit
  exception specifications of [except.spec]/7 to /9; the rest of S14's list (a virtual
  assignment operator); S18's small gaps (the composite type of member pointers with
  similar but not identical member types, class names in `Ty.describe`); [class.cdtor]/2's unspecified values
  (the provenance of glvalues obtained from `this`); S24's small follow-ups
  (a redeclaration by a qualified name that is not a definition, default arguments in block-scope function
  declarations, `extern` declarations, with `extern` on anonymous unions and the linkage of variables'
  redeclarations, [dcl.stc]/6's variable lines, the C++ ill-formed messages that still differ from the
  reference's, among them the access messages of member names); the using-enum-declarators S35 leaves out (a
  simple-template-id and a
  splice-type-specifier, with templates and reflection; an opaque-enum-declaration's enumeration);
  [class.member.lookup]/6 for unqualified names in a class being defined (only the lookups semantic analysis
  makes are compared today; S31's `struct S { struct x {}; x a; int x; };` among them); the source manager's file
  names in messages; only after those, the performance of the states' lookups (each allocation's list is scanned)
  and of the log's reads.
