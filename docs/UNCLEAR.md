# Where the draft is unclear

This file records each place where the working draft (`spec/draft/source/*.tex`) is unclear, ambiguous, silent or
self-contradictory, as kijun met it: the wording, the reading kijun takes and where that reading is recorded (MODEL.md's
[I] entries and the code comments naming the rule), and what Clang and GCC actually do, from probes run when the entry
was written or last updated. The probes are in `tests/unclear/<entry>.N.cpp` (the gate does not run them), each with the
commands and the observed results in a comment at its top, so that a later session can rerun them when the compilers
change. Rules are cited by stable name and paragraph, counted in the tracked draft. Started in S60; earlier sessions'
candidate Core issues are recorded in MODEL.md and not yet copied here.

### [class.dtor]/7: does a union's defaulted destructor become deleted when its default constructor is not trivial?

- **Wording**: "A defaulted destructor for a class `X` is defined as deleted if ... `X` is a union and overload resolution
  to select a constructor to default-initialize an object of type `X` either fails or selects a constructor that is either
  deleted or not trivial, or ..." (P3074R7). Read as written, `union U { int a = 5; };` (a default member initializer
  makes the default constructor non-trivial, [class.default.ctor]/3) and `union U { int a; U() : a(1) {} };` (a
  user-provided default constructor) have deleted destructors, so `U u;` is ill-formed; programs valid since C++11 become
  ill-formed. Readings: (a) as written; (b) the rule is not meant for unions whose members all have trivial destructors
  (the issues ask to narrow it).
- **kijun**: (b), as a policy: the rule is not applied (MODEL.md, the destructor section's "[I] Policy for CWG2999 and
  CWG3189"; `Env.unionDtorDeleted` and the comment at `dtorDeleted` in `elabClass`, `formal/Cxx/Sema/Elab.lean`, mirrored
  in `src/lang/sema.cpp`). So `class-dtor-7-union-first-rule.3.cpp`, a union whose variant member has a non-trivial
  destructor and whose default constructor is user-provided, has a trivial destructor and runs (exit 7).
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 5; probe 2 accepted, exit 1;
  probe 3 rejected, `error: attempt to use a deleted function` (its rule before P3074R7: a variant member with a non-trivial
  destructor).
- **GCC** (g++ (GCC) 16.2.0, same flags): probe 1 accepted, exit 5; probe 2 accepted, exit 1; probe 3 rejected,
  `error: use of deleted function ‘U::~U()’`.
- Clang and GCC agree with each other and with kijun on probes 1 and 2; on probe 3 both follow the pre-P3074R7 rule
  (catalogue `union-variant-member-destructor`), so no compiler implements (a).
- **Status**: CWG2999 and CWG3189 (as MODEL.md names them; the issue list was not checked this session). Probes:
  `tests/unclear/class-dtor-7-union-first-rule.{1,2,3}.cpp`.

### [class.dtor]/7: does the second rule for unions (a variant member with a default member initializer) apply under that policy?

- **Wording**: "... or `X` has a variant member `V` of class type `M` (or possibly multidimensional array thereof) where
  `V` has a default member initializer and `M` has a destructor that is non-trivial, or," (the sub-bullet ends with a stray
  "or,"). Readings: (a) it applies independently of the first rule; (b) it falls with the first rule, as part of the same
  P3074R7 change the issues question.
- **kijun**: (a), since the issues concern the first rule and this one is narrower than the rule it replaced (MODEL.md,
  the same [I]; `Env.unionDtorDeleted`), also through an anonymous union member, whose variant members are the enclosing
  union's ([class.union.anon]/4). `class-dtor-7-union-second-rule.1.cpp` is ill-formed.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): rejected, `error: attempt to use a deleted function`.
- **GCC** (16.2.0, same flags): rejected, `error: use of deleted function ‘U::~U()’`.
- Both agree with kijun (by their pre-P3074R7 rule, which deletes it too).
- **Status**: candidate Core issue (only whether CWG2999/CWG3189 extend to it; the stray "or," is editorial). Probe:
  `tests/unclear/class-dtor-7-union-second-rule.1.cpp`.

### [class.dtor]/7, /8: is the destructor of a class whose anonymous union member has a variant member with a non-trivial destructor trivial?

- **Wording**: /7 deletes a non-union class's defaulted destructor only for "any non-variant potentially constructed
  subobject"; /8 makes a destructor trivial if "either `X` is a union or for all of the non-variant non-static data members
  of `X` that are of class type ..., each such class has a trivial destructor". The anonymous union member is non-variant
  and its class is a union, so its destructor is trivial, and so is the enclosing class's, although its variant member's
  destructor is not; /13 destroys no anonymous union. Readings: (a) as written, trivial and not deleted; (b) the rule before
  P3074R7, deleted.
- **kijun**: (a) (MODEL.md's union section, S60's [D]s; `Env.membersTrivialDtor`, `subDtorUnusable` in `elabClass`).
  `class-dtor-7-anonymous-union-member.1.cpp` runs, exit 7, no destructor output.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): rejected, `error: attempt to use a deleted function`.
- **GCC** (16.2.0, same flags): rejected, `error: use of deleted function ‘X::~X()’`.
- Clang and GCC agree with each other, against kijun: both keep the pre-P3074R7 rule (catalogue
  `union-variant-member-destructor`, probe 2). The wording itself reads one way; the entry records that the change is
  silent on whether the old behaviour was meant to go for non-union classes too.
- **Status**: not checked against the issue list; catalogue `union-variant-member-destructor`. Probe:
  `tests/unclear/class-dtor-7-anonymous-union-member.1.cpp`.

### [class.base.init]/14: does a non-delegating constructor potentially invoke the destructor of every variant member?

- **Wording**: "In a non-delegating constructor, the destructor for each potentially constructed subobject of class type
  is potentially invoked"; the potentially constructed subobjects are the direct non-static data members ([special]/7),
  so every variant member, of a union and of an anonymous union member ([class.mem.general]/3). [class.default.ctor]/2's
  last rule makes a defaulted default constructor deleted only for a subobject that "is non-variant or ... has a default
  member initializer", and [except.ctor]/3 destroys only subobjects known to be initialized (its note: variant members
  "nominated explicitly by a mem-initializer or designated-initializer-clause or that have a default member initializer").
  Readings: (a) every variant member's destructor, so `union U { D d; int i; U() : i(1) {} ~U() {} };` with a deleted
  `~D` is ill-formed, and so is the implicit definition of a non-deleted default constructor of `union U { D d; int i; }`;
  (b) only those of the variant members the initialization knows to be initialized.
- **kijun**: (b), [I] (MODEL.md 14, S60; `Env.knownVariants`, the [class.base.init]/14 check in `ctorInitsOf`,
  `formal/Cxx/Sema/Elab.lean`; C++ `knownVariants`). Probes 1 to 3 run (exit 1), probe 4 is ill-formed.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1, 2, 3 accepted, exit 1; probe 4 rejected,
  `error: attempt to use a deleted function`.
- **GCC** (16.2.0, same flags): probes 1, 2, 3 accepted, exit 1; probe 4 rejected, `error: use of deleted function
  ‘D::~D()’`.
- Clang and GCC agree with each other and with kijun's reading.
- **Status**: candidate Core issue. Probes: `tests/unclear/class-base-init-14-variant-member.{1,2,3,4}.cpp`.

### [except.ctor]/3: which variant members does aggregate initialization know to be initialized?

- **Wording**: "A subobject is known to be initialized if it is not an anonymous union member and its initialization is
  specified ... in [dcl.init.aggr] for aggregate initialization"; the note: "can include variant members that were nominated
  explicitly by a mem-initializer or designated-initializer-clause or that have a default member initializer". For an
  anonymous union element initialized by `{}` ([dcl.init.aggr]/6: its first member copy-initialized from `{}`), the variant
  member's initialization is specified in [dcl.init.aggr] but nominated by nothing; for a named union element `u` of a
  class aggregate, `u` is known to be initialized and has a trivial destructor, and whether `u.s` is known to be
  initialized by the enclosing initialization is not said. Readings: (a) every variant member whose initialization
  [dcl.init.aggr] specifies, through any depth; (b) only those the note lists; (c) only those of anonymous union elements,
  the element itself being excluded, any of them initialized.
- **kijun**: (c) (MODEL.md 14, S60; `Env.anonDone` in `formal/Cxx/Sema/Elab.lean`, C++ `anonDone`): probes 1 and 2 destroy
  `s` (`S~c`); probe 3 does not (`Sc`), `u` being the subobject known to be initialized, which the machine destroys
  trivially.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): all three rejected, `error: attempt to use a deleted function`
  (pre-P3074R7 deleted destructors).
- **GCC** (16.2.0, same flags): probe 1 rejected, `error: use of deleted function ‘X::<unnamed union>::~<constructor>()’`;
  probe 2 accepted, exit 0, output `S~c`; probe 3 rejected, `error: use of deleted function ‘U::~U()’`.
- GCC agrees with kijun on probe 2; the others cannot show the behaviour, both compilers rejecting them by their
  pre-P3074R7 rules.
- **Status**: candidate Core issue. Probes: `tests/unclear/except-ctor-3-aggregate-variant-member.{1,2,3}.cpp`.
