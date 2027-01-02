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

### [class.dtor]/18, [basic.life]/11: is the implicit destruction of an object of a class with a trivial destructor undefined after an explicit destructor call ended its lifetime?

- **Wording**: [class.dtor]/18: "Once a destructor is invoked for an object, the object's lifetime ends; the behavior is
  undefined if the destructor is invoked for an object whose lifetime has ended. [Example: If the destructor for an object
  with automatic storage duration is explicitly invoked, and the block is subsequently left in a manner that would
  ordinarily invoke implicit destruction of the object, the behavior is undefined.]", and [expr.prim.id.dtor]/3's example
  `C().C::~C(); // undefined behavior: temporary of type C destroyed twice` with `struct C { };`, neither with a condition
  on triviality; but [basic.life]/11 makes the implicit destructor call undefined only "if `T` has a non-trivial
  destructor", its footnote calling those "an object for which a destructor will be called implicitly". Readings: (a) the
  implicit destruction invokes the trivial destructor too ([class.dtor]/14 lists the implicit invocations without a
  triviality condition), so it is undefined by /18; (b) a trivial destructor is not "called implicitly" in /11's sense,
  and the block's exit after the explicit call is defined.
- **kijun**: (a) (MODEL.md 9.1, the S61 [I]; `checkDestroyEnded` in `formal/Cxx/Eval/Machine.lean`, the comment naming
  [class.dtor]/18, mirrored in `src/lang/machine.cpp`), for block exits, temporaries, termination and the destructor of an
  enclosing object alike: probe 1 is undefined ("an object whose lifetime an explicit destructor call ended is destroyed
  again, its trivial destructor invoked (MODEL.md 9.1 [I]) [class.dtor]/18"), probes 2 and 3 are ill-formed.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0 (nothing observes it); probe 2
  rejected, `error: static assertion expression is not an integral constant expression` with `note: destroying object 's'
  whose lifetime has already ended`; probe 3 rejected, the same error, `note: destroying object 'C()' whose lifetime has
  already ended`.
- **GCC** (g++ (GCC) 16.2.0, same flags): probe 1 accepted, exit 0; probe 2 rejected, `error: non-constant condition for
  static assertion`, then `error: destroying ‘s’ outside its lifetime`; probe 3 rejected, `error: destroying ‘<anonymous>’
  outside its lifetime`.
- Clang's and GCC's constant evaluators agree with each other and with kijun's (a); a run cannot show the difference.
- **Status**: candidate Core issue (not checked against the issue list). Probes:
  `tests/unclear/class-dtor-18-trivial-implicit-destruction.{1,2,3}.cpp`; `tests/run/ub-dtor-call-block-exit-trivial.cpp` and
  `ill-dtor-call-constant-block-exit-trivial.cpp` test kijun's reading.

### [stmt.dcl]/2, [basic.life]/2: is the exit of the block of an automatic object of scalar type undefined after a pseudo-destructor call ended its lifetime?

- **Wording**: [expr.call]/4: a call whose postfix-expression names a pseudo-destructor "destroys the object of scalar type
  denoted by the object expression"; [basic.life]/2: the lifetime of an object of non-class type ends when "the object is
  destroyed"; [stmt.dcl]/2: on a transfer of control out of its scope "all block variables with automatic storage duration
  that are active at P and not at Q are destroyed". No rule says what destroying a scalar whose lifetime has ended does:
  [class.dtor]/18 is about destructors, [basic.life]/11 about types with a non-trivial destructor, [basic.life]/8 about
  accesses. Readings: (a) defined, destroying it a second time having no effect; (b) undefined by analogy with
  [class.dtor]/18.
- **kijun**: (a) (MODEL.md 9.1, the S61 [I]; `endLifetime` and `checkDestroyEnded`, which considers only objects of class type,
  in `formal/Cxx/Eval/Machine.lean`, mirrored in `src/lang/machine.cpp`): probe 1 exits 0, probe 2 is a constant expression
  (exit 0).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0; probe 2 rejected, `error: static assertion
  expression is not an integral constant expression`, `note: destroying object 'i' whose lifetime has already ended`.
- **GCC** (16.2.0, same flags): probe 1 accepted, exit 0; probe 2 rejected, `error: non-constant condition for static
  assertion`, then `error: destroying ‘i’ outside its lifetime`.
- Clang and GCC agree with each other ((b) in their constant evaluators) and not with kijun.
- **Status**: candidate Core issue (not checked). Catalogue `pseudo-destructor-block-exit-constant` (Clang and GCC,
  `tests/deviations/pseudo-destructor-block-exit-constant.sem.cpp`). Probes:
  `tests/unclear/stmt-dcl-2-pseudo-destructor-block-exit.{1,2}.cpp`.

### [basic.lookup.qual.general]/1, /4: may the nested-name-specifier of a pseudo-destructor name designate a scalar type?

- **Wording**: /1: "If a name ... is followed by a `::`, it shall ... designate a namespace, class, enumeration, or dependent
  type"; but /4's own example writes `p->C::I::~I()` and `q->I1::~I2()` with `I` and `I1` typedef-names of `int`, as do
  [expr.prim.id.dtor]/3's `0 .T::~T(); // OK` and [class.dtor]/19's note `p->I::~I()`. Readings: (a) /1 as written, the
  examples ill-formed; (b) a nested-name-specifier designating a scalar type is allowed where a `~` follows it (the
  pseudo-destructor names the examples show).
- **kijun**: (b) (MODEL.md's destructor section, the S61 [I]; `dtorName` and `nestedWithPrefix` in
  `formal/Cxx/Syntax/Parser.lean`, the comment naming [basic.lookup.qual.general]/4, mirrored in `src/lang/parse.cpp`):
  `nestedName` already gives the type a typedef-name of `int` designates, and only a destructor name may continue after it.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1 and 2 accepted, exit 0.
- **GCC** (16.2.0, same flags): probes 1 and 2 accepted, exit 0.
- Both agree with each other and with kijun.
- **Status**: candidate Core issue (editorial at least; not checked). Probes:
  `tests/unclear/basic-lookup-qual-general-1-scalar-nested-name.{1,2}.cpp`; `tests/run/dtor-call-lookup-example.cpp` and
  `pseudo-dtor-no-effect.cpp`.

### [basic.indet]/1: what value has an object a placement new-expression default-initializes in storage that held an object?

- **Wording**: [expr.new]/10: "Objects created by a new-expression have dynamic storage duration"; [basic.indet]/1: "When
  storage for an object with automatic or dynamic storage duration is obtained, ... If the object has dynamic storage
  duration, ... the bytes have indeterminate values"; and "If no initialization is performed for an object ..., such a byte
  retains its initial value until that value is replaced". `int i = 1; new (&i) int;` obtains no storage: the
  non-allocating form returns the storage of `i` ([new.delete.placement]/2), whose bytes hold the value 1. Readings: (a) the
  new object has dynamic storage duration, so its bytes are indeterminate and reading it is undefined ([basic.indet]/2);
  (b) no storage is obtained, so the bytes keep the values the old object gave them (reading gives 1); (c) the storage of an
  automatic variable, so erroneous values.
- **kijun**: (a) (MODEL.md 9.1, the S62 [I]; `Alloc.indet`, `reuseAt` and `readAt` in `formal/Cxx/Eval/Machine.lean`, the
  comments naming [basic.indet]/1, /2, mirrored by `Cell::indet` in `src/lang/machine.cpp`): probe 1 is undefined, probe 2
  ill-formed. The same marks make [basic.life]/2's example (`new(&x) S(x.m)`, read before the new-initializer wrote it)
  undefined.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 1 at -O0 and -O2 ((b) in effect); probe 2
  rejected, `error: static assertion expression is not an integral constant expression`, `note: read of uninitialized object
  is not allowed in a constant expression` ((a)).
- **GCC** (16.2.0, same flags): probe 1 accepted, exit 1 at -O0 and exit 0 at -O2 (the old value not kept: (a)); probe 2
  rejected, `error: non-constant condition for static assertion`, `error: accessing ‘i’ outside its lifetime`.
- Clang's and GCC's constant evaluators agree with each other and with kijun; their binaries differ at -O2.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/basic-indet-1-placement-new-default.{1,2}.cpp`;
  `tests/run/ub-placement-new-indeterminate.cpp`, `ill-placement-new-constant-indeterminate.cpp`.

### [intro.object]/2: is an object created in the storage of a member of an object under construction its subobject?

- **Wording**: "If an object is created in storage associated with a subobject e ..., the created object is a subobject of
  e's containing object if the lifetime of e's containing object has begun and not ended, and ..."; [basic.life]/2: the
  lifetime of an object of class type begins when "its initialization (if any) is complete", so not before its constructor
  returns. In a constructor's body, `new (&m) M{2}` for a member `m` creates a complete object, not `m`'s corresponding direct
  subobject; `m` is not transparently replaceable by it ([basic.life]/9) and does not name it (/10). Readings: (a) as written,
  the new object unrelated to `this->m` (in a constant expression, not a core constant expression by [expr.const.core]/2.20);
  (b) an object under construction counts as within its lifetime here, so the new object is the member.
- **kijun**: (a) (MODEL.md 9.1, the S62 [I]; `placeTarget` in `formal/Cxx/Eval/Machine.lean`, the comment naming
  [intro.object]/2, mirrored in `src/lang/machine.cpp`): at run time the program stops as not in the reference yet (what a
  later access designates is not modelled), in the constant mode it is not a core constant expression.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): `tests/run/later-placement-new-constructor-body.cpp` accepted, exit 2;
  `tests/deviations/constexpr-placement-new-member-under-construction.sem.cpp` accepted, exit 0 ((b)).
- **GCC** (16.2.0, same flags): the same, exit 2 and exit 0 ((b)).
- Clang and GCC agree with each other and not with kijun's (a).
- **Status**: candidate Core issue (not checked). Catalogue `constexpr-placement-new-member-under-construction` (Clang and
  GCC). Probes: those two files.

### [basic.type.qualifier]/1, [intro.object]/2: is the object a placement new-expression creates in the storage of a const member a const object?

- **Wording**: [basic.life]/9's second bullet makes a const member of a complete object that is not const transparently
  replaceable ("the complete object of o1 is not const"), and [intro.object]/2 makes the created object, of the allocated
  type ignoring cv-qualification, a subobject of the member's containing object; [basic.type.qualifier]/1: "A const object is
  an object of type const T or a non-mutable subobject of a const object". For `struct S { const int c; int k; };`, `new
  (const_cast<int*>(&s.c)) int(5)` creates an object of type `int`. Readings: (a) the new subobject is a const object, of the
  member's declared type, so `*p = 6` through the new-expression's result is undefined ([dcl.type.cv]/4); (b) it is of type
  `int`, not const, so the modification is defined.
- **kijun**: (a) (MODEL.md 9.1, the S62 [I]; the machine keeps `ClassLayout.constMembers`' constness for the member's storage,
  `constMemberAlong` in `formal/Cxx/Eval/Machine.lean`, mirrored in `src/lang/machine.cpp`); creating the object is no
  modification and is defined, also in a constant expression (`tests/deviations/constexpr-placement-new-const-member.sem.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 6; probe 2 rejected, `error: static assertion
  expression is not an integral constant expression`, `note: modification of object of const-qualified type 'const int' is not
  allowed in a constant expression`, at the new-expression itself (the creation taken for a modification, which the
  catalogue records).
- **GCC** (16.2.0, same flags): probe 1 accepted, exit 6; probe 2 rejected, `error: non-constant condition for static
  assertion`, `error: modifying a const object ‘* p’ is not allowed in a constant expression`, at the assignment ((a)).
- GCC's constant evaluator agrees with kijun; Clang's rejects earlier; their binaries do not show it.
- **Status**: candidate Core issue (not checked). Catalogue `constexpr-placement-new-const-member` (Clang). Probes:
  `tests/unclear/basic-type-qualifier-1-placement-new-const-member.{1,2}.cpp`.

### [expr.const.core]/2: does a delete-expression whose operand is the null pointer value deallocate a region of storage allocated within the evaluation?

- **Wording**: [expr.const.core]/2.21 excludes "a delete-expression, unless it deallocates a region of storage allocated
  within the evaluation of E". For the null pointer value [expr.delete]/5 invokes no destructor and /6 makes it unspecified
  "whether a deallocation function will be called", and a library deallocation function called with it "has no effect"
  ([basic.stc.dynamic.deallocation]/4). Readings: (a) by the letter, such a delete-expression deallocates nothing, so an
  evaluation of it is not a core constant expression; (b) the bullet is meant to exclude only deallocations of storage from
  outside the evaluation, and a delete-expression that deallocates nothing is constant.
- **kijun**: (a) (MODEL.md 9.2, the S63 [I]; `.deleteObj` in `formal/Cxx/Eval/Machine.lean`, `NotConstant.deleteStorage`,
  mirrored by `TK::DeleteObj` in `src/lang/machine.cpp`): the probe is ill-formed. At run time the delete-expression does
  nothing (the policy calls no deallocation function, DESIGN.md component 1).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): accepted; exit 1 ((b)).
- **GCC** (16.2.0, same flags): accepted; exit 1 ((b)).
- Clang and GCC agree with each other, against kijun's reading.
- **Status**: candidate Core issue (not checked); catalogue `constexpr-delete-null-pointer` (Clang and GCC). Probe:
  `tests/unclear/expr-const-core-2-delete-null.1.cpp`; `tests/deviations/constexpr-delete-null-pointer.sem.cpp`.

### [expr.delete]/2: is a pointer value a placement new-expression gave "a pointer value that resulted from a previous non-array new-expression"?

- **Wording**: [expr.delete]/2: "the value of the operand of delete may be a null pointer value, a pointer value that
  resulted from a previous non-array new-expression, or a pointer to a base class subobject of an object created by such a
  new-expression. If not, the behavior is undefined"; a placement new-expression ([expr.new]/19) is a non-array
  new-expression. Readings: (a) any non-array new-expression, the placement ones included: `int x; delete new (&x) int;`
  satisfies /2 and is undefined only by the deallocation function's precondition ([new.delete.single]/10), while `S* q = new
  (p) S(2); delete q;` for storage `new S(1)` obtained is defined; (b) only a new-expression whose allocation function
  allocated the storage, so `delete q` would need the pointer of the first new-expression (which designates the new object
  by [basic.life]/10).
- **kijun**: a pointer to the object of an allocation a non-placement new-expression made, or to a base class subobject of
  it, whatever new-expression created the object there (MODEL.md 9.1, the S63 [I]; `.deleteObj` in
  `formal/Cxx/Eval/Machine.lean`, `Alloc.dynamic`): probes 1 and 2 are defined (exit 2), probe 3 undefined by /2's message
  (under (a) it is undefined too, by [new.delete.single]/10). Both readings give these outcomes; they differ only in the rule
  named.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, output `cdcd`, exit 2; probe 2 accepted, exit 2;
  probe 3 accepted, the binary aborts in `free()` ("free(): invalid pointer"), exit 134.
- **GCC** (16.2.0, same flags): the same for all three.
- Clang and GCC agree with each other and with kijun's outcomes.
- **S67**: the readings now differ in outcome. In storage a call of `operator new` by its operator-function-id returned
  (`void* p = operator new(sizeof(S)); S* q = new (p) S(1); delete q;`), no non-placement new-expression made the allocation: by
  (b) `delete q` is undefined; by (a) /2 holds, the destructor runs, and /6, /10 call `operator delete(void*, std::size_t)` with
  the value the placement new-expression's allocation function returned (`p`) and `sizeof(S)`, so it is defined when the storage
  was requested for that size and undefined by [new.delete.single]/11 otherwise. **kijun** takes (a) for such storage (MODEL.md
  9.1's S67 [I]; `.deleteObj` in `formal/Cxx/Eval/Machine.lean`, `Alloc.call`): probe 4 is defined (exit 0), probe 5 undefined
  by [new.delete.single]/11 (`operator new(100)` for a 4-byte `S`). **Clang** and **GCC** (same versions and flags): probes 4
  and 5 accepted, output `cd`, exit 0; with `-fsanitize=address` (through `asan-run`) probe 4 reports nothing and probe 5
  reports "new-delete-type-mismatch" for both, the sized deallocation's size against the allocation's, which is reading (a)'s
  undefined case. Clang and GCC agree with each other and with kijun.
- **S69**: an object of another type a placement new-expression created in the storage a non-placement new-expression obtained
  (`long* p = new long(1); L2* q = new (p) L2{1, 2}; delete q;`, MODEL.md 9.1's S69 [D]). **kijun** keeps reading (a) for it, as
  S67 does for an allocation function call's storage: the destructor, then `operator delete(void*, std::size_t)` with the address
  of the block and the size of the deleted object, defined when that is the size the allocation function was passed (probe 6,
  exit 3; `tests/run/storage-reuse-new-expression-delete.cpp`) and undefined by [new.delete.single]/11 otherwise (probe 7, an
  `int` in a `long`'s storage; `ub-storage-reuse-delete-size.cpp`); by (b) both are undefined. **Clang** and **GCC** (same
  versions and flags): both probes accepted, exit 3 and 2; with `-fsanitize=address` probe 6 reports nothing and probe 7
  "new-delete-type-mismatch", reading (a)'s undefined case. They agree with each other and with kijun.
- **S71**: a placement new-expression of an `int` at the start of storage `operator new` returned whose objects implicit object
  creation already created, an `int[1]` chosen by an access through a pointer converted before (`int* q = static_cast<int*>(p);
  *q = 1; new (p) int(2); delete q;`, probe 8): under one member of `K` the new `int` is the array's first element
  ([intro.object]/2), under another it transparently replaces the single `int` created there ([basic.life]/9, /10); a new reading
  question: is an array element a placement new-expression created "a non-array object created by a previous new-expression"
  (/2)? **kijun** takes reading (a) and yes (MODEL.md 9.4's S71 [I]; `viaElem` in `.deleteObj`, `Alloc.placedFirst`): under every
  member `q` points to the object that new-expression created and `operator delete(void*, std::size_t)` gets the block's start
  and `sizeof(int)`, so the outcome does not depend on the member: defined when the storage was requested for one `int` (probe 8,
  exit 0), undefined by [new.delete.single]/11 for two (probe 9); without the placement new-expression undefined by /2
  (`ub-implicit-object-delete-implicit.cpp`). **Clang** and **GCC** (same versions and flags): both probes accepted, exit 0; with
  `-fsanitize=address` probe 8 reports nothing and probe 9 "new-delete-type-mismatch" for both, reading (a)'s outcome. They agree
  with each other and with kijun.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/expr-delete-2-placement-new.{1,...,9}.cpp`;
  `tests/run/new-placement-reuse-delete.cpp`, `constexpr-new-placement-reuse-delete.cpp`, `ub-delete-placement-automatic.cpp`,
  `operator-new-placement-delete-expression.cpp`, `ub-operator-new-delete-expression-wrong-size.cpp`,
  `storage-reuse-new-expression-delete.cpp`, `ub-storage-reuse-delete-size.cpp`.

### [basic.compound]/6, [expr.const.core]/2: may a core constant expression compare a pointer into storage a delete-expression deallocated?

- **Wording**: [basic.compound]/6: for a pointer value not valid in the context of an evaluation, "If E either is a boolean
  conversion or is performed by a unary +, additive, three-way comparison, relational, or equality operator, the behavior
  is implementation-defined"; [expr.const.core]/2 lists undefined behavior, not implementation-defined behavior.
  Readings: (a) the comparison is a core constant expression, its result the implementation's definition; (b) the
  implementation-defined result is not known during translation, so the evaluation is not constant.
- **kijun**: (a), the result that of a pointer to the object it pointed to (MODEL.md 9.2's S53 [I], extended in S63 to
  storage a delete-expression deallocated; `ptrCmp` in `formal/Cxx/Eval/Machine.lean`; DESIGN.md component 1's policy
  entry): the probe exits 0.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): accepted; exit 0 (`p == q && p != nullptr` true in the static_assert and
  at run time).
- **GCC** (16.2.0, same flags): accepted; exit 0.
- Clang and GCC agree with each other and with kijun.
- **Status**: candidate Core issue (not checked). Probe: `tests/unclear/basic-compound-6-deallocated-compare.1.cpp`;
  `tests/run/constexpr-new-dangling-compare.cpp`, `new-delete-dangling-compare.cpp`.

### [expr.eq]/4.1, [basic.stc.dynamic.allocation]/2: do the results of two `new int[0]` compare unequal?

- **Wording**: [expr.new]/8: "When the value of the expression is zero, the allocation function is called to allocate an
  array with no elements"; [basic.stc.dynamic.allocation]/2: the value an allocation function returns is "a non-null pointer
  value p0 different from any previously returned value p1"; [expr.eq]/4.1: "If one pointer represents the address of a
  complete object, and another pointer represents the address one past the last element of a different complete object,
  the result of the comparison is unspecified." The result of `new int[0]` points past the end of an array object of no
  elements, whose address it also is. Readings: (a) each such pointer represents both the address of its (empty) complete
  object and the address one past its last element, so /4.1 makes `p != q` unspecified; (b) /4.1 needs a pointer to an
  object, and the two addresses differ by [basic.stc.dynamic.allocation]/2 (no array allocation overhead is required to be
  added), so they compare unequal.
- **kijun**: (a), by the letter (MODEL.md 9.1's S64 [I] on arrays of no elements; `ptrCmp` in `formal/Cxx/Eval/Machine.lean`,
  unchanged): probe 1 stops as `unspecified`, probe 2 is ill-formed ([expr.const.core]/2's bullet on unspecified
  comparisons).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 1 (unequal); probe 2 rejected ("static assertion
  expression is not an integral constant expression", its note: "comparison against pointer ... that points past the end of
  a complete object has unspecified value").
- **GCC** (16.2.0, same flags): probe 1 accepted, exit 1; probe 2 rejected ("non-constant condition for static assertion",
  for another reason: the result "refers to a result of 'operator new'").
- Clang and GCC agree with each other; Clang's constant evaluator reads it as kijun does, and both binaries give unequal
  addresses.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/expr-eq-4-zero-element-arrays.{1,2}.cpp`.

### [expr.new]/7: what is the bound of `new T[]()`?

- **Wording**: "If the nofun-type-id or new-type-id denotes an array type of unknown bound, the new-initializer shall not be
  omitted; the allocated object is an array with n elements, where n is determined from the number of initial elements
  supplied in the new-initializer ([dcl.init.aggr], [dcl.init.string])"; `()` is a new-initializer, and by
  [dcl.init.general]/16.4 it value-initializes the object, which supplies no initial elements. Readings: (a) n is 0, an
  array of no elements; (b) `()` supplies no initial elements to count ([dcl.init.aggr]/11 counts the clauses of a
  brace-enclosed initializer-list), so n is not determined and the program is ill-formed.
- **kijun**: (a), since S65 (before, not decided: a stop). The sentence's "the number of initial elements supplied in the
  new-initializer" is a number for every new-initializer the sentence allows: `()` supplies none, so the number is zero, as for
  `{}` (which [dcl.init.aggr]/11 counts as zero clauses); /7's "shall not be omitted" is met, and nothing in the paragraph
  limits it to new-initializers with elements; reading (b) needs the references to [dcl.init.aggr] and [dcl.init.string] to
  restrict which new-initializers may appear, which they do not say. The value-initialization of an array of no elements
  initializes nothing ([dcl.init.general]/9.2). Recorded in MODEL.md 9.1's S65 [I] and at `.newArr` in
  `formal/Cxx/Sema/Elab.lean` (C++ `Sema::newArrayExpr`); tested by the catalogue entry `new-array-unknown-bound-value-init`.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, re-probed in S65): rejects both probes ("cannot determine allocated array
  size from initializer").
- **GCC** (16.2.0, same flags, re-probed in S65): accepts both: probe 1 exits 0; probe 2 prints `x` (no constructor or
  destructor runs: n is 0).
- GCC agrees with kijun's reading; Clang takes reading (b).
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/expr-new-7-unknown-bound-parens.{1,2}.cpp`; catalogue
  `new-array-unknown-bound-value-init` (Clang).

### [expr.new]/8: is a floating-point bound that is negative after truncation to zero, or beyond std::size_t, invalid?

- **Wording**: "If the expression in a noptr-new-declarator is present, it is implicitly converted to std::size_t. The value
  of the expression is invalid if the expression is of non-class type and its value before converting to std::size_t is
  less than zero; ... its value is such that the size of the allocated object would exceed the implementation-defined
  limit"; "If the value of the expression is invalid after converting to std::size_t: ..."; [conv.fpint]/1: a floating-point
  value whose truncated value cannot be represented in the integer type makes the conversion undefined. For `-0.5` the value
  before conversion is less than zero, so it is invalid, while its conversion alone would give 0; for `-1.5` and `1e30` the
  conversion is undefined, and the limit's "its value" may be the value before or after the conversion. Readings for `1e30`
  (and `-1.5`): (a) the value before the conversion is judged by the bullets (less than zero; exceeding the limit), which
  make it invalid, so the new-expression throws (or gives the null pointer value with a nothrow form) and the undefined
  conversion's result is never used; (b) the conversion comes first and is undefined.
- **kijun**: (a), since S65 (before, not decided: a stop). /8's bullets judge "the value of the expression" itself, the first
  bullet explicitly before the conversion, and the paragraph says what happens "if the value of the expression is invalid":
  no allocation function is called, the converted value is used for nothing; a specific rule for the values it names is
  taken over [conv.fpint]/1's general one. A value less than zero (`-0.5`, `-1.5`, a negative infinity) is invalid by the first
  bullet; a value whose truncated value times the element size exceeds the maximum size (2^63 - 1 bytes, DESIGN.md
  component 1), a positive infinity included, by the third; a NaN by neither, its conversion undefined ([conv.fpint]/1).
  Otherwise the bound is the truncated value. A constant bound with an invalid value is ill-formed (/8.1). Recorded in MODEL.md
  9.1's S65 [I], in `FloatArith.boundValue` (`formal/Cxx/Sema/FloatArith.lean`, C++ `boundValueFloat`) and at `.newArr` and
  the machine's `.newArray`.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, re-probed in S65): probe 1 (`-0.5`) accepted, exit 1: no exception,
  against /8's first bullet; probe 2 (`1e30` at run time) accepted, exit 2: it throws std::bad_alloc (not
  std::bad_array_new_length: the catalogue's `new-array-floating-invalid-bound`); probe 3 (`new int[1e30]`, a constant bound)
  accepted, the binary terminates with an uncaught std::bad_alloc (exit 134), though /8 makes an invalid constant bound
  ill-formed; probe 4 (`new (std::nothrow) int[d]` with `d` -0.5) accepted, exit 0: a non-null pointer, no null result.
- **GCC** (16.2.0, same flags, re-probed in S65): rejects all four ("expression in new-declarator must have integral or
  enumeration type"), a rule of earlier drafts (an integral or unscoped enumeration type), not this draft's "implicitly
  converted" (the catalogue's `new-array-floating-bound`).
- Clang and GCC disagree with each other and each with the draft on some probe; neither follows kijun's reading of probe 1.
- **Status**: candidate Core issue for the out-of-range case (not checked). Probes:
  `tests/unclear/expr-new-8-floating-bound.{1,2,3,4}.cpp`; catalogue `new-array-floating-bound` (GCC),
  `new-array-floating-invalid-bound` (Clang and GCC), `new-array-floating-negative-constant` (Clang).

### [expr.new]/8, [expr.const.core]/2: is an invalid bound met within a constant evaluation ill-formed, or a throw?

- **Wording**: /8: "If the value of the expression is invalid after converting to std::size_t: if the expression is a
  potentially evaluated core constant expression, the program is ill-formed; otherwise, ... the new-expression terminates
  by throwing an exception of a type that would match a handler of type std::bad_array_new_length"; [expr.const.core]/2
  excludes "a construction of an exception object, unless the exception object ... [is] destroyed within the evaluation of
  E" and "a ... new-expression that would throw an exception where no definition of the exception type is reachable". In
  `constexpr int f(int n) { ... new int[n] ... }` the expression `n` is not a core constant expression by itself (it reads
  a parameter), but its value is known in the evaluation of `f(-1)`. Readings: (a) "the expression" is judged by itself:
  the new-expression throws, and the evaluation of `f(-1)` is not constant by the exception bullets, unless a handler of
  the evaluation destroys the exception object (probe 2 constant); (b) the expression is judged within the enclosing
  evaluation, and the program is ill-formed.
- **kijun**: (a) (MODEL.md 9.2's S64 [D]; `NotConstant.badArrayNewLength`, `.badArrayNewLengthUnreachable` in
  `formal/Cxx/Sema/Elab.lean`, `.newArray` in `formal/Cxx/Eval/Machine.lean`): probe 1 is ill-formed, the static_assert's
  condition not constant (no definition of std::bad_array_new_length reachable); probe 2, the invalid bound within a try
  block of the evaluation, stops (slice 4 of the constant evaluation of calls); a bound that is itself a core constant
  expression with an invalid value is ill-formed wherever it appears (`tests/run/ill-new-array-negative-constant*.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 rejected ("static assertion expression is not an integral
  constant expression", note "cannot allocate array; evaluated array bound -1 is negative"); probe 2 rejected (Clang 21 does
  not evaluate try blocks' handlers in constant evaluation).
- **GCC** (16.2.0, same flags): probe 1 rejected ("non-constant condition for static assertion": "'void
  __cxa_throw_bad_array_new_length()' called without 'std::bad_array_new_length' being defined"); probe 2 accepted, exit 0:
  reading (a).
- Clang and GCC agree on probe 1, with each other and with kijun; GCC's probe 2 follows reading (a).
- **Status**: not a Core issue as far as checked (reading (a) is the letter); recorded for the probes. Probes:
  `tests/unclear/expr-new-8-constant-evaluation.{1,2}.cpp`.

### [expr.new]/29, /30: is `operator new(std::size_t, std::align_val_t)` called through a new-placement a "placement allocation function"?

- **Wording**: /29: "For a non-placement allocation function, the normal deallocation function lookup is used to find the
  matching deallocation function ([expr.delete]). For a placement allocation function, the selection process is described
  below"; /30: "Each candidate whose parameter-type-list is not identical to that of the allocation function, ignoring their
  respective first parameters, is removed ... If a usual deallocation function is selected, the program is ill-formed." The
  terms "placement allocation function" and "non-placement allocation function" are not defined; /19 defines a placement
  new-expression by its syntax. In `new (std::align_val_t(16)) S` the new-placement supplies the alignment argument, and
  [new.delete.single]/6 calls `operator new(size, alignment)` the "corresponding non-placement function" of the nothrow form.
  Readings: (a) an allocation function a placement new-expression calls is a placement allocation function: its matching
  deallocation function is `operator delete(void*, std::align_val_t)`, a usual deallocation function
  ([basic.stc.dynamic.deallocation]/3), so every such new-expression is ill-formed; (b) `operator new(std::size_t,
  std::align_val_t)` is a non-placement allocation function (as [new.delete.single]/6 names it, and as /20 calls it without a
  new-placement for a type with new-extended alignment): the normal lookup, [expr.delete]/9, which for a type without
  new-extended alignment prefers a function without an alignment parameter and selects `operator delete(void*, std::size_t)`;
  called on the exception path for storage the aligned function returned, its precondition fails ([new.delete.single]/11:
  undefined).
- **kijun**: (b) (MODEL.md 14's S65 [I]; `Env.usualDealloc` for the aligned form at `.newE` and `.newArr` in
  `formal/Cxx/Sema/Elab.lean`, the machine's exception path of `.newObj` and `.newArray`): the draft's own wording names the
  aligned form a non-placement function, CWG2592's direction is the same, and reading (a) would make well-formed-looking
  programs that both compilers accept ill-formed (probe 3). The nothrow forms are placement allocation functions under both
  readings (called "by a placement version of a new-expression", [new.delete.single]/5): their matching deallocation functions
  are the nothrow `operator delete`s, which are not usual.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): accepts all three probes with no diagnostic; probe 1 prints `cA16h` (it
  calls `operator delete(void*, std::align_val_t)` with 16 when the constructor throws: neither reading's function, the one
  /30 would select and then diagnose), exit 3; probe 2 exits 3; probe 3 exits 5.
- **GCC** (16.2.0, same flags): the same as Clang on all three.
- Clang and GCC agree with each other; neither diagnoses reading (a)'s usual deallocation function, and both call a deallocation
  function whose precondition holds, which reading (b)'s undefined behaviour allows.
- **Status**: CWG2592 ("Missing definition for placement allocation/deallocation function", open; its proposed resolution
  defines a usual allocation function as one with no parameter after the first or only a `std::align_val_t`, reading (b)),
  checked on the issue list in S65. Probes: `tests/unclear/expr-new-30-aligned-placement-dealloc.{1,2,3}.cpp`; the run test
  `tests/run/ub-new-aligned-exception-path.cpp`.
- **S78** (types with new-extended alignment, 2026-12-31): reading (b) kept. (1) `new (std::align_val_t(64)) S` for `S` aligned to
  32: /20's first argument list `(std::size_t, std::align_val_t(32), std::align_val_t(64))` matches nothing, the second selects
  `operator new(std::size_t, std::align_val_t)` with 64 (MODEL.md 3's S78 [D]); the normal lookup's function is
  [expr.delete]/9's for `S`, passed 32 (/10), so the exception path is undefined ([new.delete.single]/11;
  `tests/run/ub-new-extended-alignment-exception-path.cpp`). Probe 4: Clang 21.1.8 and GCC 16.2.0 (`-std=c++2c
  -pedantic-errors`, the global functions replaced) print `new 32 64`, `delete(void*, align 64)`, exit 0: they pass the
  new-placement's alignment, which neither reading gives. (2) The exception path of a plain `new S` for such an `S`: /29's
  "normal deallocation function lookup" read as [expr.delete]/9's whole selection, whose size bullet ("If the type is complete
  ... the function with a parameter of type std::size_t is selected") gives `operator delete(void*, std::size_t,
  std::align_val_t)`; probe 5: both compilers call the sized `operator delete(void*, std::size_t)` for a type without
  new-extended alignment but the unsized `operator delete(void*, std::align_val_t)` for one with it (`new 4`, `delete(void*, 4)`,
  `new 32 32`, `delete(void*, align 32)`, exit 0). Both functions' preconditions hold, so kijun, which performs the replaceable
  functions (DESIGN.md component 7), cannot observe the choice: not catalogued (a probe needs a program's replacement of the
  global functions, outside the subset). Clang and GCC agree with each other on both probes. CWG2812 ("Allocation with explicit
  alignment", drafting, revision 121c, read 2026-12-31) asks case (1) and lists the fallback to `operator new(std::size_t,
  std::align_val_t)` S78 takes. Probes: `tests/unclear/expr-new-30-aligned-placement-dealloc.{4,5}.cpp`.

### [expr.delete]/2: is an array placement new-expression's result, in place of an array new-expression's array object, a pointer value that resulted from an array new-expression whose allocation function was not a non-allocating form?

- **Wording**: [expr.delete]/2: "In an array delete expression, the value of the operand of delete may be a null pointer value
  or a pointer value that resulted from a previous array new-expression whose allocation function was not a non-allocating
  form", with the footnote "For nonzero-length arrays, this is the same as a pointer to the first element of the array created
  by that new-expression". After `S* q = new S[2]{...}; S* p = new (q) S[2]{...};` the pointer `q` designates the new array's
  first element ([basic.life]/10), and `p == q`. Readings: (a) the condition is on the pointer value: `p` and `q` are one value,
  a pointer to the first element of the array object that occupies the storage the allocating array new-expression obtained, so
  `delete[] q` and `delete[] p` are both defined and destroy the new elements; (b) it is on the expression the value came from:
  `delete[] q` is defined, `delete[] p` undefined, though their values are equal; (c) by the footnote, the array created by the
  allocating new-expression no longer exists, so `delete[] q` is undefined too.
- **kijun**: (a) (MODEL.md 9.1's S66 [I]; `.deleteArray` in `formal/Cxx/Eval/Machine.lean`, which tests the allocation an array
  new-expression made, `Alloc.arrayNew`, and the pointer to its array object's first element, whatever new-expression created the
  array there): probes 1 and 2 are defined, probe 3 a constant expression. The machine's pointer values carry no record of the
  new-expression they came from, and nothing in the draft says a pointer value has one; S63's entry above takes the same reading
  for single objects.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, output `c1c2c3c4d4d3`, exit 5; probe 2 accepted, the same
  output, exit 4; probe 3 rejected ("static assertion expression is not an integral constant expression", note "placement new
  would change type of storage from 'int' to 'int[2]'": Clang rejects every such array placement new-expression in a constant
  evaluation, catalogue `constexpr-placement-new-array`).
- **GCC** (16.2.0, same flags): probes 1 and 2 as Clang; probe 3 accepted, exit 4.
- Clang and GCC agree with each other and with kijun at run time; GCC's constant evaluator agrees with kijun on probe 3.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/expr-delete-2-array-placement-new.{1,2,3}.cpp`;
  `tests/run/new-array-placement-dynamic-delete.cpp`, `ub-new-array-placement-delete-automatic.cpp`; catalogue
  `constexpr-placement-new-array` (probe 4).

### [basic.life]/2, [expr.new]/8: does an array placement new-expression of no elements reuse the storage its placement argument points to?

- **Wording**: [expr.new]/8: "When the value of the expression is zero, the allocation function is called to allocate an array
  with no elements"; [basic.life]/2: the lifetime of an object ends when "the storage which the object occupies is ... reused by
  an object that is not nested within o", and "When evaluating a new-expression, storage is considered reused after it is
  returned from the allocation function". For `new (buf) int[n]` with `n == 0` the allocation function returns `buf`'s address,
  and the array object created has no elements. Readings: (a) an array of no elements occupies no storage, so it reuses none and
  `buf`'s elements stay within their lifetimes; (b) the storage the allocation function returned is reused when it returns, so
  the lifetimes of the objects at that address (`buf[0]`, and `buf` itself?) end. [expr.const.core]/2's new-expression bullet is
  clear on its own: no object is transparently replaceable by an array of no elements ([basic.life]/9: none of its type has
  storage it exactly overlays), so such a new-expression is never a core constant expression.
- **kijun**: (a) at run time: no storage reused, no lifetime ended, the value the placement argument (MODEL.md 9.1's S66 [I];
  `.newArray` in `formal/Cxx/Eval/Machine.lean`, `n == 0`); a placement argument that does not point to an object of the element
  type or into an array of them, or into storage whose duration has ended, stops. In the constant mode the bullet:
  `NotConstant.placementNew` (probes 3 and 4 ill-formed).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 5; probe 2 accepted, output `cc=dd`, exit 0; probe 3
  rejected ("static assertion expression is not an integral constant expression", note "destroying object 'buf[0].v' whose
  lifetime has already ended": its constant evaluator takes reading (b) for the class array); probe 4 accepted, exit 5.
- **GCC** (16.2.0, same flags): probes 1 and 2 as Clang; probes 3 and 4 accepted, exit 5 (reading (a), and no check of the
  bullet).
- At run time Clang and GCC agree with each other and with kijun's reading (a) (neither binary can show a lifetime ended, only
  that the values stay); in constant evaluation Clang's probe 3 takes (b) and its probe 4 (a), and neither applies the bullet
  (catalogue `constexpr-placement-new-array-no-elements`, Clang and GCC).
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/basic-life-2-array-placement-no-elements.{1,2,3,4}.cpp`;
  `tests/run/new-array-placement-no-elements.cpp`, `new-array-placement-no-elements-class.cpp`.

### [intro.object]/14, /16, [basic.life]/9: what does a pointer an allocation function returned point to after a placement new-expression creates an object at its start?

- **Wording**: [intro.object]/16: "any implicit or explicit invocation of a function named operator new or operator new[]
  implicitly creates objects in the returned region of storage and returns a pointer to a suitable created object"; /14: the
  pointer "points to that object, if that value would result in the program having defined behavior"; [basic.life]/9: a pointer
  to an object o1 points to o2 after o2 is created in its storage if o1 is transparently replaceable by o2 (same type, ignoring
  cv, among the conditions). After `void* p = operator new(sizeof(S)); new (p) S{4};`, what does `static_cast<S*>(p)` point to,
  converted before the placement new-expression (probes 1, 2) or after it (probe 3)? Readings: (a) for an implicit-lifetime `S`,
  the call created an `S` at `p`, which the new `S` transparently replaces, so both conversions give a pointer to the new object;
  (b) for an `S` that is not of an implicit-lifetime type (probe 2's user-provided destructor) no implicitly created object can
  be of type `S`, so a pointer obtained before points to whatever was created (an object pointer-interconvertible with an `S`
  member, an aggregate whose first member is an `S`, or nothing) and its use is undefined unless such an object exists; (c) the
  conversion after the placement new-expression ([expr.static.cast]/12) finds the new `S` only if `p` points to an object `S` is
  pointer-interconvertible with, which again is the implicitly created one's choice.
- **kijun**: since S68, (a) for probe 1 and, for probe 2, the choice of an implicitly created implicit-lifetime aggregate
  `W { S s; }` (its destructor is not user-provided, [class.prop]/8) whose member `s` the pointer converted before points to and
  which the new `S` becomes, its storage exactly overlaying `s`'s and of its type ([intro.object]/2: a corresponding direct
  subobject, transparently replacing `s`, [basic.life]/9, /10): the use is defined under some choice, so kijun runs it (MODEL.md
  9.1's S68 [D]: a pointer converted from `void*` before any object exists designates the storage's start, resolved by its type
  where it is used, `resolveAt` in `formal/Cxx/Eval/Machine.lean`); the conversion after (c) as S67 (`fromVoid`). All three
  probes exit 4. S67 stopped on probes 1 and 2.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1, 2, 3 accepted, exit 4 at -O0 and -O2; AddressSanitizer reports
  nothing for probe 1 (rerun in S68: the same).
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other and with kijun on all three probes.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/intro-object-14-pointer-before-placement.{1,2,3}.cpp`;
  `tests/run/operator-new-pointer-after-placement.cpp`, `implicit-object-pointer-before-placement.cpp`,
  `implicit-object-pointer-before-placement-not-implicit-lifetime.cpp`.

### [intro.object]/14, [basic.stc.dynamic.allocation]/2: does a call that implicitly creates no object return "a pointer to a suitable created object"?

- **Wording**: [intro.object]/13: the operation "implicitly creates and starts the lifetime of zero or more objects"; /14: it
  "select[s] one of the implicitly-created objects whose address is the address of the start of the region of storage, and
  produce[s] a pointer value that points to that object", and "If no such pointer value would give the program defined behavior,
  the behavior of the program is undefined"; [basic.stc.dynamic.allocation]/2: a request for zero size returns "a non-null
  pointer value p0 different from any previously returned value". For `operator new(0)`, or a call whose result is only compared
  and passed to `operator delete`, the set chosen may be empty (no object fits in zero bytes). Readings: (a) with no object
  created the pointer value represents the address of the start of the storage, pointing to no object, and the program is
  defined; (b) with no implicitly created object there is no pointer value "that points to that object", so the program is
  undefined unless some object is created, impossible for a zero-size request.
- **kijun**: (a): the allocation function's result is a pointer to the start of the storage, holding no object (MODEL.md 9.1's
  S67 [D], `Alloc.noObj`), which compares, converts to and from `void*` and is passed on; probes 1 and 2 are defined (exit 3,
  exit 0).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 3; probe 2 accepted, exit 0 (-O0 and -O2).
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other and with kijun.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/intro-object-14-zero-objects.{1,2}.cpp`;
  `tests/run/operator-new-zero-size.cpp`, `operator-new-pointer-compare.cpp`.

### [intro.object]/16: does an invocation of the non-allocating `operator new(std::size_t, void*)` implicitly create objects?

- **Wording**: [intro.object]/16: "Except during constant evaluation, any implicit or explicit invocation of a function named
  operator new or operator new[] implicitly creates objects in the returned region of storage and returns a pointer to a suitable
  created object". The non-allocating forms ([new.delete.placement]/2, /5) are functions named `operator new` and `operator
  new[]`, which "return ptr" and perform "no other action"; [basic.stc.dynamic.general]/1's note says they "do not perform
  allocation or deallocation". Readings: (a) as written: every placement new-expression (its implicit invocation) and every
  explicit call such as `operator new(sizeof(float), &x)` implicitly creates objects in the storage of an existing object, which
  can end that object's lifetime ([basic.life]/2) and make `*static_cast<float*>(...) = 2.0f` on an `int`'s storage defined
  (probe 1); (b) only the replaceable allocation functions, which obtain storage.
- **kijun**: S70: (a) for an explicit call: its invocation implicitly creates objects in the region (its size argument's bytes at
  its pointer argument, the entry on [intro.object]/14 and the non-allocating form's region below), chosen at the first operation
  whose definedness depends on them (MODEL.md 9.1's S70 [D], 9.4's S70 [I]; `nonAllocCall`, `viewChoose` in
  `formal/Cxx/Eval/Machine.lean`): the empty set where it keeps the operation defined (probe 1: the result points to `x`, and the
  float write is undefined under it), objects in an array of unsigned char whose bytes are indeterminate or erroneous, else a stop
  (probe 1 stops: a float over the int's bytes would take its value from their representation); during constant evaluation
  nothing (/16's "Except"). A placement new-expression keeps S62's model, in which its own invocation creates no object: whatever
  objects the invocation created in the region, the new-expression's object reuses that storage at once ([basic.life]/2) or
  becomes their subobject ([intro.object]/2), and no pointer to them is ever produced (the new-expression's result points to its
  own object), so no later operation can depend on them and the empty set is as good as any choice (MODEL.md 9.4's S70 [I]). The
  explicit non-allocating deallocation functions are ordinary calls.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0 (-O0 and -O2).
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other; no binary can tell the readings apart here (both give the stored value back).
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/intro-object-16-non-allocating-form.1.cpp` (S70: kijun now
  stops at the float write, a float created over the int's bytes taking its value from them; the header's kijun line updated);
  `tests/run/operator-new-non-allocating-call.cpp` (before S70 `later-operator-new-non-allocating-call.cpp`),
  `operator-new-non-allocating-*.cpp`, `later-operator-new-non-allocating-other-type.cpp`.

### [basic.stc.dynamic.allocation]/2, [expr.new]: may a placement new-expression create an object larger than the storage an allocation function returned?

- **Wording**: [basic.stc.dynamic.allocation]/2: "it returns the address of the start of a block of storage whose length in bytes
  is at least as large as the requested size"; [expr.new]/22 and the non-allocating form ([new.delete.placement]/2) put no
  requirement on the size of the storage the placement argument points to, and [basic.life]/1, /2 speak of "the storage which the
  object occupies" without saying that it must have been obtained. For `void* p = operator new(2); new (p) long(1);` the object
  occupies bytes beyond the requested size. Readings: (a) undefined: the bytes beyond the requested size are not storage the
  program obtained, and the object's storage would overlap what may be another object's; (b) defined if the implementation's
  block happens to be large enough ("at least as large"); the draft names no undefined behaviour.
- **kijun**: a stop naming the case (MODEL.md 9.1's S67 [D]: `firstObj`, `placeFirst` in `formal/Cxx/Eval/Machine.lean`), not
  undefined, since the draft names no rule.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): accepted, exit 1 (-O0 and -O2); with `-fsanitize=address` (through
  `asan-run`): "heap-buffer-overflow" at the store.
- **GCC** (16.2.0, same flags): the same, AddressSanitizer included.
- Clang and GCC agree with each other; their sanitizers take reading (a).
- **Status**: candidate Core issue (not checked). Probe: `tests/unclear/basic-stc-dynamic-allocation-2-larger-object.1.cpp`;
  `tests/run/later-operator-new-placement-too-large.cpp`.

### [new.delete.single]/11: which allocation function "returned ptr" after a placement new-expression?

- **Wording**: [new.delete.single]/11: "If present, the size argument is equal to the size argument passed to the allocation
  function that returned ptr". After `void* p = operator new(100); S* q = new (p) S(1); delete q;` two allocation functions
  returned `p`: `operator new(std::size_t)` (size argument 100) and the non-allocating `operator new(std::size_t, void*)` the
  placement new-expression called (size argument `sizeof(S)`); the delete-expression passes `sizeof(S)` ([expr.delete]/10).
  Readings: (a) the replaceable function that allocated the block ([new.delete.single]/10's "allocated by an earlier call"), so the
  precondition fails and the call is undefined; (b) the last one, the non-allocating form, so it holds.
- **kijun**: (a) (MODEL.md 9.1's S67 [I], `.deleteObj` and `deallocCall` in `formal/Cxx/Eval/Machine.lean`): `ub-operator-new-
  delete-expression-wrong-size.cpp` is undefined by [new.delete.single]/11.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): the probe, which replaces the sized and unsized `operator delete` to print
  the size, accepted, output `4`, exit 0: the sized function is called with `sizeof(S)`; AddressSanitizer reports
  "new-delete-type-mismatch" for the same program without the replacement (`tests/unclear/expr-delete-2-placement-new.5.cpp`).
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other; their sanitizers take reading (a), as kijun does.
- **Status**: candidate Core issue (not checked). Probe: `tests/unclear/new-delete-single-11-placement-size.1.cpp`; see also the
  [expr.delete]/2 entry above.

### [class.prop]/8, [ub:intro.object.implicit.pointer]: is an aggregate whose destructor is deleted an implicit-lifetime class?

- **Wording**: [class.prop]/8: "A class S is an implicit-lifetime class if it is an aggregate whose destructor is not
  user-provided or it has at least one trivial eligible constructor and a trivial, non-deleted destructor";
  [dcl.fct.def.default]/5: "A function is user-provided if it is user-declared and not explicitly defaulted or deleted on its
  first declaration"; [dcl.init.aggr]/1 puts no condition on the destructor. The informative annex's example
  ([ub:intro.object.implicit.pointer]) has `struct X { int a, b; ~X() = delete; };` with the comment "deleted destructor makes
  X a non-implicit-lifetime class" and calls `p->a = 1` for `X* p = (X*)std::malloc(sizeof(struct X))` undefined. Readings:
  (a) by the normative text `X` is an aggregate whose destructor is not user-provided, so an implicit-lifetime class, and the
  example is wrong; (b) the example states the intent: a deleted destructor excludes the first bullet too ("non-deleted" read
  into both bullets).
- **kijun**: (a), the normative text over the informative annex (`ClassInfo.implicitLifetime` in `formal/Cxx/Sema/Elab.lean`,
  `ClassLayout.implicitLifetime`; MODEL.md 9.4's S68 [I]): `tests/run/implicit-object-deleted-destructor.cpp` exits 0.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted (`__builtin_is_implicit_lifetime(X)` holds, and so do the
  probe's other two assertions); the run test accepted, exit 0 at -O0 and -O2.
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other and with kijun's reading (a).
- **Status**: candidate Core issue (an example of the annex contradicting [class.prop]/8; not checked). Probes:
  `tests/unclear/class-prop-8-deleted-destructor.1.cpp`; `tests/run/implicit-object-deleted-destructor.cpp`.

### [intro.object]/13, [basic.life]/2: can implicit object creation create a union with an active member?

- **Wording**: [intro.object]/13: the operation "implicitly creates and starts the lifetime of zero or more objects of
  implicit-lifetime types", with the note "Such operations do not start the lifetimes of subobjects of such objects that are not
  themselves of implicit-lifetime types" (so, by implication, it may start those of subobjects that are); [basic.life]/2: "if the
  object is a union member or subobject thereof, its lifetime only begins if that union member is the initialized member in the
  union, or as described in [class.union], [class.copy.ctor], [class.copy.assign], and [obj.lifetime]", which does not list
  [intro.object]. For `union U { int i; float f; }; U* u = static_cast<U*>(operator new(sizeof(U))); int* pi = &u->i; *pi =
  3;`, readings: (a) the call may create the `U` with `i` active (an object of an implicit-lifetime type at the storage's start,
  nested within the union), so the write is defined; (b) no union member's lifetime begins by implicit object creation, the
  union has no active member, and the write through `pi` (not an assignment whose left operand nominates the member,
  [class.union.general]/5) is undefined.
- **kijun** (S69, decided): reading (b) (MODEL.md 9.4's S69 [I], `implicitActive` in `formal/Cxx/Eval/Machine.lean` and
  `src/lang/machine.cpp`). The argument: [basic.life]/2's exception is the rule for every union member, and it is exhaustive
  ("only begins if"); its list names [obj.lifetime], whose `std::start_lifetime_as` is itself an operation that implicitly
  creates objects, so the omission of [intro.object]/13's general implicit object creation is deliberate, not an oversight: the
  one implicit object creation that begins a union member's lifetime is the one listed. A set of objects containing an `int` at
  the storage of `u->i` is no way around it: by [intro.object]/2 such an `int`, created in storage associated with the member
  whose containing union is within its lifetime, exactly overlaying it and of its type, would be that member, a union member
  whose lifetime [basic.life]/2 does not begin, against /13's "starts the lifetime"; so no set of implicitly created objects makes
  `u->i` active, and [class.union.general]/6's note ("the active member of a union can only be changed by the use of a placement
  new-expression" where /5 does not apply) agrees. An assignment whose left operand nominates the member makes it active
  (`tests/run/implicit-object-union.cpp`, exit 0); every other access or member function call through a member before any member
  is active is undefined: a scalar read as before (`ub-implicit-object-union-read-before-write.cpp`, its message unchanged), and
  now the write through a pointer (`tests/run/ub-implicit-object-union-pointer-write.cpp`, before S69 a stop). What would make
  (a) the rule: [basic.life]/2 adding [intro.object] to its list, or /13 saying that the objects it creates include active members
  of unions.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted (`__builtin_is_implicit_lifetime(U)` holds);
  `ub-implicit-object-union-pointer-write.cpp` accepted, exit 0 at -O0 and -O2. No binary can tell the readings apart (S68;
  rerun in S69 with the same results); the constant evaluators cannot meet the case (`operator new` is not constexpr).
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other; kijun takes reading (b), which no binary contradicts.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/basic-life-2-implicit-union.1.cpp`;
  `tests/run/ub-implicit-object-union-pointer-write.cpp`, `implicit-object-union.cpp`,
  `ub-implicit-object-union-read-before-write.cpp`.

### [basic.life]/10: does a name of an object whose storage an object of another type reused designate an object of its type created there later?

- **Wording**: [basic.life]/10: "After the lifetime of an object has ended and before the storage which the object occupied is
  reused or released, if a new object is created at the storage location which the original object occupied and the original
  object was transparently replaceable by the new object, a pointer that pointed to the original object ... or the name of the
  original object will automatically refer to the new object". For `int i = 0; new (&i) float(1.5f); new (&i) int(2); return i;`
  the float's creation is the reuse that ends `i`'s lifetime ([basic.life]/2). Readings: (a) the reuse that ends the lifetime
  opens the window, and the next creation, the int's, is within it: `i` designates the new int (exit 2); (b) the storage "is
  reused" by the float, so the window closed when it opened, and `i` still designates the old int, whose read is undefined.
- **kijun**: reading (a) (MODEL.md 9.1's S69 [I]; `placeRegion` and `regionWanted` in `formal/Cxx/Eval/Machine.lean`, S62's
  `placeTarget` for a pointer to the old object). Under (b) /10 would never apply to an object whose lifetime a placement
  new-expression ended, while [ptr.launder]'s example (`new (const_cast<X*>(p)) const X{5}; // p does not point to new object
  because its type is const`) has it apply to exactly such an object, replaced while within its lifetime, but for the const: so
  the reuse that ends the lifetime does not close the window, and an intervening object of another type does not either. Probe 1
  exits 2 (`tests/run/storage-reuse-scalar-back-name.cpp`); probe 2, a class with a non-trivial destructor put back before
  block exit, runs its destructor (output `~`, exit 0), as [basic.life]/11 allows once "another object of the original type"
  occupies the storage.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 2; probe 2 accepted, output `~`, exit 0, at -O0 and
  -O2, `-fsanitize=address,undefined` reporting nothing. The constant evaluator cannot show it: the float's placement
  new-expression is not a core constant expression ([expr.const.core]/2: a float transparently replaces no int), and both
  compilers reject the static_assert variant (probe 3: "static assertion expression is not an integral constant expression"), as
  kijun does.
- **GCC** (16.2.0, same flags): the same ("non-constant condition for static assertion" for the static_assert variant).
- Clang and GCC agree with each other and with kijun's reading.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/basic-life-10-replace-after-reuse.{1,2,3}.cpp`;
  `tests/run/storage-reuse-scalar-back.cpp`, `storage-reuse-scalar-back-name.cpp`, `storage-reuse-scalar-in-class.cpp`.

### [basic.life]/2, [intro.object]/2: is a subobject whose storage was not reused within its lifetime after the reuse of part of its complete object's storage?

- **Wording**: [basic.life]/2: the lifetime of an object o ends when "the storage which the object occupies is released, or is
  reused by an object that is not nested within o". For `struct P { int a; int b; } p{1, 2}; new (&p.b) float(1); return p.a;`
  the float, not nested within `p` (no array of unsigned char provides it storage, [intro.object]/3, /4), reuses part of `p`'s
  storage, so `p`'s lifetime ends, and `p.b`'s; `p.a`'s storage is not reused, and no bullet names a subobject whose complete
  object's lifetime ended. Readings: (a) `p.a` is within its lifetime (no rule ends it), and `p.a`, a member access through the
  glvalue `p`, which [basic.life]/8 lets "the properties of the glvalue that do not depend on its value" be used, reads 1; (b) a
  subobject is within its lifetime only while its complete object is ([basic.life]/7's bullet "the pointer is used to access a
  non-static data member" for `(&p)->a`, and the member access's object expression refers to an object outside its lifetime), so
  the read is undefined. The same for `int buf[2] = {1, 2}; new (buf + 1) int[1]{5}; return buf[0];`.
- **kijun**: not decided (MODEL.md 9.1's S69 [I]; `Alloc.partly`, `endedCase` and `partlyStop` in `formal/Cxx/Eval/Machine.lean`):
  an access to, a member function call for and a delete-expression of such a subobject stop; an access to the object itself,
  or to a subobject whose storage was reused, is undefined under both readings, and so is its implicit destruction
  ([basic.life]/11, [class.dtor]/18). What would settle it: a sentence in [basic.life]/2 that the lifetime of a subobject ends
  with its complete object's, or that it does not. S70 read [basic.life]/1, /2, /7, /8, [intro.object]/2, /5, [class.cdtor]/1 and
  [expr.ref] again: no rule ties a subobject's lifetime to its complete object's ([intro.object]/5 defines the complete object only;
  [basic.life]/2 ends a non-class object's lifetime when it "is destroyed", and no destructor runs here; [class.cdtor]/1 is about
  construction and destruction); and reading (b)'s rule, [basic.life]/7's member-access bullet and /8's, applies only "after the
  lifetime of an object has ended and before the storage which the object occupied is reused or released", which is itself unclear
  for storage reused in part: if partly reused storage is "reused", /7 and /8 no longer apply to `p` and nothing makes `p.a`
  undefined (reading (a)); if only wholly reused storage is, they apply and the member access is undefined (reading (b)). Still not
  decided; the stops stay.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1 and 2 accepted, exit 1 (the old value), at -O0 and -O2,
  `-fsanitize=address,undefined` reporting nothing. The constant evaluator cannot show it: the float's or array's placement
  new-expression is not a core constant expression, so the static_assert variant (probe 3) is rejected ("static assertion
  expression is not an integral constant expression"), as kijun does.
- **GCC** (16.2.0, same flags): the same (probe 3: "non-constant condition for static assertion").
- Clang and GCC agree with each other and with reading (a); kijun stops where the readings differ.
- **S71**: two more variants probed: the base class form (`struct B { int b; }; struct D : B { int d; }; D d{}; d.b = 1; new
  (&d.d) float(1.5f); return d.b;`, probe 4) and an access through a pointer obtained before the reuse (`int* pa = &p.a; new
  (&p.b) float(1); return *pa;`, probe 5), which avoids the member access through `p` after the reuse (reading (b)'s
  [basic.life]/7 member-access bullet then does not apply, but the object `*pa` points to is still the subobject whose lifetime is
  in question); with their constant-evaluation variants (probes 6, 7). **Clang** and **GCC** (same versions; `-std=c++2c
  -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probes 4 and 5 accepted, exit 1 (the old value),
  no sanitizer report; probes 6 and 7 rejected, Clang "static assertion expression is not an integral constant expression" (note
  "placement new would change type of storage from 'int' to 'float'"), GCC "non-constant condition for static assertion" (note
  "cast from 'void*' is not allowed in a constant expression because pointed-to type 'int' is not similar to 'float'"): neither
  constant evaluator gets as far as the subobject's lifetime. kijun: probe 4 stops earlier (S69's stop on a placement new-expression
  in the storage of an object of a class with base classes), probe 5 stops on the subobject (`partlyStop`), probes 6 and 7
  ill-formed by the placement new-expression ([expr.const.core]/2). They agree with each other and with reading (a).
  **Proposed resolution**, one sentence for each reading: (a) add to [basic.life]/2 "The lifetime of a subobject of o whose
  storage is not reused does not end when the lifetime of o ends because part of its storage is reused."; (b) add "When the
  lifetime of an object ends because its storage is reused, the lifetimes of all its subobjects end." (and say in /7, /8 that
  storage reused in part counts as reused for the objects that occupied the part reused only).
- **Status**: candidate Core issue. Checked against the CWG issue list (revision 121c, cplusplus.github.io/CWG/issues/, read
  2026-12-30): no issue is about partial reuse of a complete object's storage or about a subobject's lifetime after its complete
  object's ends; rechecked in S72 (2026-12-30): still revision 121c, no new issue; rechecked in S73 (2026-12-31): still revision
  121c (dated 2026-12-10), no new issue (CWG3064, open, "Mishandling of placement-new in lifetime rules", is about pointers used
  before an object's lifetime starts, not partial reuse). Related: CWG1530 (drafting, "Member access in out-of-lifetime objects": what "access a non-static data member"
  means in /7, /8, on which reading (b)'s argument for `p.a` rests), CWG2721 (CD7, "When exactly is storage reused?": when, in a
  new-expression, not how much), CWG2960 (open, "Introduce discontiguous object lifetime"). Rechecked in S82 (2027-01-01): still revision 121c (issues up to CWG3270), no new issue on partial reuse (CWG1530 drafting, CWG2960 and CWG3064 open); compilers unchanged (21.1.8, 16.2.0), probes not rerun; kijun keeps its reading. Rechecked in S83 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged, probes not rerun. Rechecked in S84 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Probes:
  `tests/unclear/basic-life-2-partly-reused.{1,...,8}.cpp`; `tests/run/later-storage-reuse-subobject-not-reused.cpp`,
  `later-storage-reuse-element-not-reused.cpp`, `later-implicit-object-placement-class-element-not-reused.cpp`. Rechecked 2027-01-02 (S90): the CWG list is still revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, so the probes were not rerun. Rechecked 2027-01-02 (S91): still revision 121c, issues up to CWG3270, no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun.
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.
- **S73**: the same question for the array S71 makes the object of class type placed first at the start of an allocation function
  call's storage the first element of (`Alloc.around`): a float placed in the storage of its second element ends that element's
  lifetime and the array's, the array's storage being partly reused (probe 8: `X* z = x + 2; z->a = 2; new (x + 1) float(1.5f);
  return z->a;`, the third element's storage not reused). kijun stops on `z->a` (`partlyStop`), as for S69's arrays; the placed object
  itself, the array's first element, stays accessible (under the members of `K` without the array it is a complete object the float
  does not overlap, MODEL.md 9.4's S73 [I]). The compiler versions are unchanged, so probes 1 to 7 were not rerun. **Clang** and
  **GCC** (21.1.8, 16.2.0, `-std=c++2c -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probe 8
  accepted, exit 2 (the old value), no sanitizer report: reading (a), as before.

- **S74**: base class subobjects and bit-fields are now walked in reused storage, so the question arises for them: a base class
  subobject whose storage (its class's non-virtual size, Itanium's nvsize) the new object does not overlap (probe 4 now reaches it:
  `d.b` stops on `partlyStop`, before S74 the placement new-expression stopped), a member of the derived class outside a base class
  subobject's reuse (probe 9: `new (static_cast<B*>(&d)) B{3}; return d.w;`), a bit-field in a byte not reused
  (`tests/run/later-storage-reuse-bit-field-not-reused.cpp`), and an empty base class subobject, which occupies no byte (the entry
  below on zero-size subobjects). kijun keeps the stop. **Clang** and **GCC** (21.1.8, 16.2.0, unchanged, so probes 1 to 8 were not
  rerun; `-std=c++2c -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probe 9 accepted, exit 2 (the old
  value), no sanitizer report: reading (a), as before. The CWG list rechecked (2026-12-31): still revision 121c; no issue on partial
  reuse. Related, found in S74's search of the issues on [basic.life] and [intro.object]: CWG2676 (open, "Replacing a complete object
  having base subobjects": its February 2023 note asks about a new object over a member whose tail padding holds other data, the entry
  below on tail padding), CWG234 (NAD, 2001, "Reuse of base class subobjects": its rationale, "already disallowed by [basic.life]
  paragraph 7", no longer matches the draft, whose /7 example does `new (this) D2` in a base class subobject's storage, kijun's
  `tests/run/ub-placement-new-base-subobject-mutate.cpp`). Rechecked in S75 (2026-12-31): the list is still revision 121c (dated 2026-12-10, issues
  up to CWG3265), no issue on partial reuse; the compilers unchanged (21.1.8, 16.2.0), so no probe was rerun; kijun keeps the stop.
  Rechecked in S76 (2026-12-31): still revision 121c (issues up to CWG3265), no issue on partial reuse; the compilers unchanged, so no
  probe was rerun. S76 reaches the question from implicit object creation too: a float a non-allocating call creates over `p.b` ends `p`
  Rechecked in S77 (2026-12-31): still revision 121c (issues up to CWG3265), no issue on partial reuse; `clang++ --version` and
  `g++ --version` unchanged (21.1.8, 16.2.0), so the probes were not rerun. Rechecked in S78 (2026-12-31): the same (revision 121c,
  issues up to CWG3265, no issue on partial reuse; compilers unchanged, probes not rerun); kijun keeps its stops. Rechecked in S79
  (2026-12-31): the same (revision 121c, issues up to CWG3265, no issue on partial reuse; compilers unchanged, probes not rerun). Rechecked in S80 (2026-12-31): revision 121c, issues up to CWG3270, the new ones (CWG3266 to
  CWG3270) not about partial reuse; compilers unchanged, probes not rerun; kijun keeps its stops. Rechecked in S81 (2026-12-31):
  still revision 121c, issues up to CWG3270, no issue on partial reuse; compilers unchanged (21.1.8, 16.2.0), probes not rerun; kijun
  keeps its stops.
  partly (`tests/run/ub-operator-new-non-allocating-subobject-other-type-block-exit.cpp`), and `p.a` then stops as after the placement;
  kijun keeps the stop. Rechecked in S85 (2027-01-01): still revision 121c (issues up to CWG3270), no issue on it, still not decided; compilers unchanged (Clang 21.1.8, GCC 16.2.0), probes not rerun. Rechecked in S86 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Rechecked in S87 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun.
- Rechecked 2027-01-01 (S88): CWG list revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun.
- Rechecked 2027-01-01 (S89): CWG list revision 121c, issues up to CWG3270 (CWG1701, CWG3024, CWG1634 open), no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun.

### [basic.life]/2, [intro.object]/8: does a reuse of storage at the address of a base class subobject of zero size end its lifetime?

- **Wording**: [intro.object]/8: "Unless it is a bit-field, an object with nonzero size shall occupy one or more bytes of storage,
  including every byte that is occupied in full or in part by any of its subobjects"; an empty base class subobject of a
  standard-layout class with no non-static data members "has zero size" (otherwise implementation-defined; Itanium: an empty base
  class subobject takes no byte). [basic.life]/2 ends an object's lifetime when "the storage which the object occupies is released,
  or is reused by an object that is not nested within o". For `struct E { }; struct D : E { int v; }; D d; new (&d.v) float(1);` the
  float reuses `d`'s and `d.v`'s storage, at `d.E`'s address. Readings: (a) `d.E` occupies no storage, so no reuse ends its
  lifetime; with `d`'s ended it is S69's subobject whose storage was not reused (the entry above), whose lifetime is unclear; (b) a
  zero-size subobject occupies the byte at its address, or ends with its containing object, so its lifetime ends.
- **kijun**: (a) (MODEL.md 9.1's S74 [I]; `overlapObjs`' `Part.base` of zero size in `formal/Cxx/Eval/Machine.lean`, comment naming
  [basic.life]/2): it never overlaps a region and counts as a subobject outside it (`Alloc.partly` for its containing object), so an
  access to it or a member function call for it stops (`partlyStop`), as for the entry above; the containing object ends wherever a
  byte of it is reused. Reading (b) would make those calls undefined, which (a) cannot rule out: Lemma A1's direction keeps the stop.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probes 1 (an E
  created in the empty base class subobject's storage, then a member function call for the old subobject) and 3 (a float over `d.v`,
  then the call) accepted, exit 0, no sanitizer report; probe 2 (probe 1 in a constant evaluation) accepted, the static_assert holding.
- **GCC** (16.2.0, same flags and builds): the same.
- Clang and GCC agree with each other; no binary can tell the readings apart (an empty class has no state to read), and the constant
  evaluators accept probe 2, which the draft makes non-constant before the question arises ([expr.const.core]/2.20.2.1: the base
  class subobject is not transparently replaceable by the E, [intro.object]/2, /7, [basic.life]/9; kijun calls it ill-formed, catalogue
  `constexpr-placement-new-base-subobject`, probe 2).
- **Status**: candidate Core issue (with the entry above). Related: CWG2324 (drafting, "Size of base class subobject": "Base class
  objects of zero size is a misleading term"), not resolved. Probes: `tests/unclear/basic-life-2-zero-size-base.{1,2,3}.cpp`;
  `tests/run/later-placement-new-base-subobject-empty-old.cpp`, `placement-new-base-subobject-empty.cpp`.

### [basic.life]/2, [class.derived.general]/5: is a base class's tail padding "storage which the [base class subobject] occupies"?

- **Wording**: [basic.life]/2 ends the lifetime of an object whose storage is reused; [intro.object]/8 requires an object to occupy
  the bytes of its subobjects, nothing about its padding; the layout of base class subobjects is unspecified
  ([class.derived.general]/5), and the object representation is defined for complete object types ([basic.types.general]/4:
  sizeof(T) bytes "taken up by a non-bit-field complete object"). For `struct B { int a; short b; B() {} }; struct D : B { short c; };`
  (Itanium: `B` is not POD for the purpose of layout, so `D::c` lies in `B`'s tail padding at offset 6, `sizeof(D) == sizeof(B)`),
  `new (&d.c) unsigned short(9)` reuses bytes 6 and 7 of `d`. Readings: (a) `d.B` occupies its data only (nvsize, 6 bytes), so it is
  not reused, and its lifetime is S69's question (the entry above), as `d`'s ends; (b) `d.B` occupies `sizeof(B)` bytes, its tail
  padding included, so its lifetime ends too (and then also `d.c`'s storage would be part of `d.B`'s).
- **kijun**: (a) (MODEL.md 9.1's S74 [I]; `partSize`'s `Part.base` in `formal/Cxx/Eval/Machine.lean`): a base class subobject
  occupies its class's non-virtual size (`ClassLayout.dsize`), the tail padding a derived class's members use belonging to them, so
  `d.a` after the reuse stops (`partlyStop`); conversely a complete `B` created in `d.B`'s storage occupies `sizeof(B)` bytes and ends
  `d.c` (`tests/run/ub-placement-new-base-subobject-tail-padding.cpp`), as CWG2676's note fears for a member.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probe 1 accepted,
  exit 1 (the old value of `d.a`), no sanitizer report; probe 2 (a constant evaluation) rejected, "static assertion expression is not
  an integral constant expression".
- **GCC** (16.2.0, same flags and builds): probe 1 the same; probe 2 rejected, "non-constant condition for static assertion".
- Clang and GCC agree with each other; the binaries read the old value, which both readings allow (under (a) the stop's question,
  under (b) undefined), and the constant evaluators reject the placement new-expression of another type first, as kijun does.
- **Status**: candidate Core issue. Related: CWG2676 (open; its February 2023 note: `new (&b.a) A{}` "potentially overwriting the data
  in the tail padding"), CWG3144 (DR, November 2026: size and padding per complete object type). Probes:
  `tests/unclear/basic-life-2-tail-padding.{1,2}.cpp`; `tests/run/placement-new-base-subobject-tail-padding.cpp`.

### [intro.object]/2, [basic.compound]/3: is an object created at a pointer past the end of a member the next member's corresponding direct subobject?

- **Wording**: [intro.object]/2: "If an object is created in storage associated with a subobject e (which may or may not be
  within its lifetime), the created object is a subobject of e's containing object if ... the storage for the new object
  exactly overlays the storage location associated with e ... the new object is of the same type as e"; [basic.compound]/3's
  note: "A pointer past the end of an object ... is not considered to point to an unrelated object of the object's type, even
  if the unrelated object is located at that address". For `struct S { int a[2]; int b; } s; int* p = new (s.a + 2) int(4);`
  the placement argument is past the end of `s.a` and represents the address of `s.b`. Readings: (a) /2 is about storage, and
  the new int's storage is `s.b`'s, so it is `s.b`'s corresponding direct subobject and `s.b` designates it; (b) the creation is
  "in storage associated with" `s.a`'s end, not with `s.b`, as the pointer does not point to `s.b`, so the new int is a complete
  object and `s.b` keeps designating the old int, whose lifetime the reuse ended.
- **kijun**: reading (a) (MODEL.md 9.1's S69 [I]; `exactObjs` and the candidates of `placeRegion`, by the bytes of the region):
  probe 1 exits 8 (`tests/run/placement-new-past-end-next-member.cpp`). In a constant expression the new-expression is
  [expr.const.core]/2's bullet, whose condition is about the pointer ("the placement argument ... points to an object that is
  transparently replaceable"), and a past-the-end pointer points to no object: probe 2 is ill-formed.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 8; probe 2 rejected ("static assertion expression
  is not an integral constant expression").
- **GCC** (16.2.0, same flags): probe 1 accepted, exit 8; probe 2 rejected ("non-constant condition for static assertion").
- Clang and GCC agree with each other and with kijun.
- **S77, the non-allocating form** (`operator new(sizeof(int), &p.a + 1)` for `struct P { int a; int b; } p{1, 2};`, the int
  written through the result, then `p.b` read; [intro.object]/13, /14, /16 with [new.delete.placement]/2): the same question for
  implicit object creation. A past-the-end pointer points to no object ([basic.compound]/3), so the empty set of objects gives
  the write through the result no defined behavior; an int must be created in the region, and by reading (a) it exactly overlays
  `p.b`, so it is `p.b`'s corresponding direct subobject and `p.b` reads 5; by reading (b) it is a complete object, `p.b`'s
  lifetime ends with the reuse and the read is undefined. kijun takes reading (a) here too (MODEL.md 9.1's S77 [I]: `nonAllocAt`
  accepts the past-the-end pointer, `viewChoose`'s exact object; `tests/run/operator-new-non-allocating-past-end-member.cpp`,
  `-past-end-element.cpp`); in a constant expression the call creates nothing ([intro.object]/16), the conversion from `void*`
  is [expr.const.core]/2's bullet (probe 4 ill-formed). Clang 21.1.8 and GCC 16.2.0 (`-std=c++2c -pedantic-errors`, -O0 and
  -O2, and `-fsanitize=address,undefined`): probe 3 accepted, exit 5, no sanitizer report; probe 4 rejected (Clang: "static
  assertion expression is not an integral constant expression"; GCC: "non-constant condition for static assertion"). They agree
  with each other and with kijun.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/intro-object-2-past-end-argument.{1,2,3,4}.cpp`;
  `tests/run/placement-new-past-end-next-member.cpp`, `tests/run/operator-new-non-allocating-past-end-member.cpp`.

### [basic.lval]/11, [basic.fundamental]/2, /7: is `signed char` "the signed type corresponding to" `char`?

- **Wording**: [basic.lval]/11: an object is type-accessible through a glvalue whose type is similar to "a type that is the signed
  or unsigned type corresponding to T_obj, or a char, unsigned char, or std::byte type"; [basic.fundamental]/2 defines the
  corresponding unsigned integer type of each standard signed integer type (`signed char` and `unsigned char` among them), and /7
  makes `char` "a distinct type that has an implementation-defined choice of "signed char" or "unsigned char" as its underlying
  type", neither a signed nor an unsigned integer type. Readings: (a) as written: no type corresponds to `char`, so a `char` read
  or written through a glvalue of type `signed char` is undefined (while `unsigned char` and `char` are named, and a `signed char`
  through `char` is fine); (b) `char` corresponds to `signed char` and `unsigned char` as its underlying type does (or the list is
  meant to include every ordinary character type), and the access is defined.
- **kijun**: (a) (MODEL.md 9.1's S70 [I]; `correspondingB` and `typeAccess` in `formal/Cxx/Eval/Machine.lean`, the comments citing
  [basic.lval]/11, mirrored in `src/lang/machine.cpp`): probes 1 and 2 are undefined.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1 and 2 accepted, exit 0, at -O0 and -O2, `-fsanitize=address,undefined`
  reporting nothing (no sanitizer checks type-accessibility).
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other; their binaries cannot show whether they treat the access as undefined (both give the value
  back, which reading (b) gives too). A constant-expression probe cannot separate the readings either: the conversion from `void*`
  of a pointer to a `char` to `signed char*` is not a core constant expression under both ([expr.const.core]/2).
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/basic-lval-11-char-signed-char.{1,2}.cpp`;
  `tests/run/ub-type-access-char-as-signed-char.cpp`.

### [expr.add]/6, [basic.lval]/11: is pointer arithmetic on a pointer to `unsigned char` into an object of another type undefined?

- **Wording**: [expr.add]/6: "For addition or subtraction, if the expressions P or Q have type "pointer to cv T", where T and the
  array element type are not similar, the behavior is undefined"; a pointer to `unsigned char` obtained from `&x` for an `int x`
  through `void*` still points to `x` ([expr.static.cast]/12), whose "array element type" is `int` ([basic.compound]/3: an object
  that is not an array element is considered the element of an array of one element). [basic.lval]/11 lets an object be accessed
  through a glvalue of type `unsigned char`, and [basic.types.general]/4 calls the object representation "the sequence of N unsigned
  char objects taken up by the object", but no rule makes `p + 1` point to its second byte. Readings: (a) as written, every such
  arithmetic, `p + 1` in probe 1, is undefined; (b) a pointer to `unsigned char` (or `char`, `std::byte`) steps through the object
  representation, as programs walking an object's bytes assume.
- **kijun**: neither: a stop naming the case (`addSimilar` in `formal/Cxx/Eval/Machine.lean`, mirrored in `src/lang/machine.cpp`;
  MODEL.md 9.1's S70 entry), the machine not modelling object representations (build order step 4), so the program in probe 1
  stops; the same arithmetic on a pointer of another type not similar to the object's (the [expr.add]/6 example's `unsigned int*`
  into an array of `int`) is undefined (`tests/run/ub-pointer-arithmetic-not-similar.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0 at -O0 and -O2, the sanitizers reporting nothing;
  probe 2 (constant evaluation) rejected, "static assertion expression is not an integral constant expression".
- **GCC** (16.2.0, same flags): probe 1 the same; probe 2 rejected, "non-constant condition for static assertion".
- Clang and GCC agree with each other; probe 2 is not a constant expression under both readings (the `void*` conversion,
  [expr.const.core]/2), as kijun says; no binary can show (a).
- **Status**: candidate Core issue. Rechecked in S80 (2026-12-31): the draft has no wording of P1839 (searched: no sentence lets a pointer
  to `unsigned char` point into or step through an object's representation); the CWG list (revision 121c, dated 2026-12-10, issues up to
  CWG3270) has no issue on it: CWG3184 (DRWP, similar types in pointer subtraction, [expr.add]/2) and CWG3232 (accepted, subtraction not
  representable in std::ptrdiff_t) are about other sentences; CWG1701 (open, "Array vs sequence in object representation": whether the
  sequence can be indexed, as `memcpy` needs) is the open question. kijun keeps the stop (since S80 also
  `tests/run/later-repr-arithmetic-into-int.cpp`); reads of byte 0 now run (the entry on char access above). Rechecked in S81
  (2026-12-31): still no P1839 wording, the CWG list unchanged (revision 121c, issues up to CWG3270, CWG1701 open); kijun keeps the
  stop; compilers unchanged, probes not rerun. Rechecked in S82 (2027-01-01): still revision 121c (issues up to CWG3270), CWG1701 still open, no P1839 wording in the tracked draft; compilers unchanged (21.1.8, 16.2.0), probes not rerun; kijun keeps its reading. Rechecked in S83 (2027-01-01): still revision 121c (issues up to CWG3270), CWG1701 still open, no P1839 wording; compilers unchanged, probes not rerun. Rechecked in S84 (2027-01-01): still revision 121c (issues up to CWG3270), CWG1701 still open, no P1839 wording; compilers unchanged, probes not rerun. Probes: `tests/unclear/expr-add-6-char-arithmetic.{1,2}.cpp`. Rechecked in S85 (2027-01-01): still revision 121c (issues up to CWG3270), CWG1701 still open; compilers unchanged (Clang 21.1.8, GCC 16.2.0), probes not rerun. Rechecked in S86 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Rechecked in S87 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Rechecked 2027-01-02 (S90): the CWG list is still revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, so the probes were not rerun. Rechecked 2027-01-02 (S91): still revision 121c, issues up to CWG3270, no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun.
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.
- Rechecked 2027-01-01 (S88): CWG list revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun. CWG1701 still open.
- Rechecked 2027-01-01 (S89): CWG list revision 121c, issues up to CWG3270 (CWG1701, CWG3024, CWG1634 open), no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun.

### [intro.object]/14, [new.delete.placement]/2: what is "the returned region of storage" of the non-allocating form, and what does it return when it creates no object?

- **Wording**: [intro.object]/16: an invocation of a function named `operator new` "implicitly creates objects in the returned region
  of storage and returns a pointer to a suitable created object"; /14: such an operation "select[s] one of the implicitly-created
  objects whose address is the address of the start of the region of storage"; [new.delete.placement]/2: `operator new(std::size_t
  size, void* ptr)` "Returns: ptr", "Intentionally performs no other action". No sentence says which bytes the region is (the
  replaceable forms' is the storage they allocate, [basic.stc.dynamic.allocation]/2), nor what is returned if the set created is
  empty, which is the only set when `ptr` points to an object whose type every later use is type-accessible through. Readings for
  the region: (a) the `size` bytes at `ptr`; (b) the storage of the object `ptr` points to, or of its complete object. For the
  result with no object created: (a) `ptr` itself, pointing to what it points to ("Returns: ptr"); (b) no pointer value "points to
  that object", so the program is undefined unless some object is created.
- **kijun**: (a) and (a) (MODEL.md 9.1's S70 [I]; `nonAllocCall`, `viewChoose`, `canonStart` in `formal/Cxx/Eval/Machine.lean`): probe 1
  exits 0 (the empty set; `p == &x` and the write is seen through `x`), probe 3 exits 0 (an int created in the 4 bytes of the array
  of unsigned char at the argument), probe 2 stops (a float over the int's bytes, whose value would come from its representation;
  build order step 4). A region beyond the storage of the argument's complete object stops.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1, 2 and 3 accepted, exit 0, at -O0 and -O2, the sanitizers reporting
  nothing.
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other and with kijun where kijun runs (probe 2's exit 0 is the float the int's representation
  gives, which kijun does not model).
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/intro-object-14-non-allocating-region.{1,2,3}.cpp`;
  `tests/run/operator-new-non-allocating-existing-object.cpp`, `operator-new-non-allocating-unsigned-char-array.cpp`.

- **S76**: a base class subobject as the argument (before S76 a stop). kijun keeps reading (a): the region is the `size` bytes at the
  base class subobject's address, its tail padding among them when `size` covers it (MODEL.md 9.1's S76 [D]; S74's [I] that a base
  class subobject does not occupy its tail padding is about the storage the subobject occupies, not about the region), so with
  `operator new(sizeof(B), pb)` for `struct B { B() {} int v; char c; }; struct D : B { char w; };` (`sizeof(D) == 8`, `d.w` at offset
  5 in `B`'s tail padding) the region holds `d.w`: a float written through the result needs a float at the start, and the maximal
  array of float (two) would end `d.w` while one float would not, so kijun stops (probe 4); reading (b) (the region the storage of the
  base class subobject, 5 bytes) would keep `d.w` under every choice. **Clang** and **GCC** (21.1.8, 16.2.0, `-std=c++2c
  -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probe 4 accepted, exit 7 (`d.w` unchanged), no
  sanitizer report, which either reading allows. The compiler versions are unchanged, so probes 1 to 3 were not rerun; kijun now runs
  probe 2 to the read of the float, where it stops (the entry below). Probe: `tests/unclear/intro-object-14-non-allocating-region.4.cpp`;
  `tests/run/operator-new-non-allocating-base-subobject.cpp`, `-virtual-base-subobject.cpp`, `-base-subobject-standard-layout.cpp`.

- **S80**: probe 2 now runs in kijun (exit 0, as both compilers): the float created over the int's bytes has the value they represent
  (the entry on created values, decided (a)); the compiler versions are unchanged, so probes 1 to 4 were not rerun.

### [intro.object]/13, [obj.lifetime], [basic.indet]/1: what are the values of objects implicitly created in storage whose bytes have values?

- **Wording**: [intro.object]/13: an operation "implicitly creates and starts the lifetime of zero or more objects of
  implicit-lifetime types ... in its specified region of storage if doing so would result in the program having defined behavior";
  nothing says what values the created objects have. [obj.lifetime]/5 says it for `std::start_lifetime_as` only: "The object
  representation of a is the contents of the storage prior to the call", each value "determined in the same manner as for a call to
  `bit_cast<U>(E)`"; [basic.indet]/1 gives values only to bytes of storage "obtained" for an object with automatic or dynamic storage
  duration. For `int x = 0x3f800000; float* f = static_cast<float*>(operator new(sizeof(float), &x)); return *f == 1.0f;` the float the
  read needs reuses `x`'s storage ([basic.life]/2), and its value is not given. Readings: (a) the objects' object representations are
  the storage's contents, as for `start_lifetime_as` (the read gives 1.0f); (b) their values are unspecified, or indeterminate (the
  read is undefined, [basic.indet]/2, or gives an unspecified value); (c) a value that the bytes do not give is no "defined
  behavior", so the choice must be one whose values make the program defined.
- **kijun**: (a), decided in S80 (MODEL.md 9.1's and 9.4's S80 [I]; `createdCells`, `regionLeaves`, `decodesAt` in
  `formal/Cxx/Eval/Machine.lean`, `Repr.decode` in `formal/Cxx/Sema/Repr.lean`): an object of a scalar type implicit object creation by a
  call of a non-allocating form creates over bytes of objects within their lifetime gets the value [bit.cast]/2 gives those bytes, as
  [obj.lifetime]/5 says of `start_lifetime_as` (a `bool` over a byte other than 0 and 1 holds no value, its read undefined by
  [conv.lval]/3.3); the alternatives (b), unspecified or indeterminate values, and (c), a value chosen to make the program defined, were
  considered: (b) contradicts both compilers and the one rule the draft gives for such a creation ([obj.lifetime]/5); (c) gives no value a
  program can predict and, where it differs from (a), assumes a choice [intro.object]/13 does not offer (it chooses objects, not values).
  Where bytes are all indeterminate or all erroneous the created objects' values are such (S70's case, under (a) and (b) alike; [bit.cast]/2
  would make a non-character object with an indeterminate bit undefined, which implicit object creation's choice avoids by creating no
  object, so the reads stay undefined). Opaque bytes (padding, a pointer's, a bit-field's, the storage of an object outside its lifetime)
  keep S76's mark and its stop at the read (`reprStop`), as did objects of class types created over bytes with values until S81, which
  extends (a) to them, to the bits of bit-fields and to padding (the entry on created objects over padding below). Before S80 (S76): not
  decided, every such read a stop. During constant evaluation [intro.object]/16 creates nothing, so the question does not arise there.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1 (the float over `x`) and 2 (an int over the zero bytes of `new unsigned
  char[4]()`) accepted, exit 0 at -O0 and -O2 (the values reading (a) gives), the sanitizers reporting nothing; probe 4
  (`std::start_lifetime_as<float>(&x)`, not in the subset) accepted, exit 0; probe 3 (the call in a constexpr function, written first
  then read, in a static_assert) rejected: "static assertion expression is not an integral constant expression", note "cast from 'void
  *' is not allowed in a constant expression because the pointed object type 'int' is not similar to the target type 'float'".
- **GCC** (16.2.0, same flags): the same for probes 1, 2 and 4; probe 3 rejected: "non-constant condition for static assertion",
  "cast from 'void*' is not allowed in a constant expression because pointed-to type 'int' is not similar to 'float'".
- Clang and GCC agree with each other and with reading (a) at run time; their constant evaluators, as kijun, create nothing during
  constant evaluation (kijun: ill-formed, [expr.const.core]/2's conversion bullet).
- **Status**: candidate Core issue. Checked against the CWG issue list (revision 121c, read 2026-12-31): no issue on the values of
  implicitly created objects; related, CWG2469 (drafting, "Implicit object creation vs constant expressions"), CWG3039 (open,
  "Undefined behavior from implicit object creation ignores observable checkpoints"), CWG3042 (open, "Implicit object creation is
  insufficient to model effective type rule of C"), CWG2675 (open, "start_lifetime_as, placement-new, and active union members").
  Rechecked in S77 (2026-12-31): still revision 121c (issues up to CWG3265); CWG2469 still drafting, CWG3039, CWG3042 and CWG2675 still
  open, no new issue: kijun keeps its stop. Rechecked in S78 (2026-12-31): the same (revision 121c, issues up to CWG3265, the four
  issues' statuses unchanged; compilers unchanged, probes not rerun). Rechecked in S79 (2026-12-31): the same (revision 121c, CWG2469
  drafting, CWG3039, CWG3042, CWG2675 open; compilers unchanged, probes not rerun). Rechecked in S80 (2026-12-31): revision 121c (issues up to CWG3270), CWG2469 drafting, CWG3039, CWG3042, CWG2675 open; CWG3219 (open,
  "Acquiring value representations and indeterminate or erroneous values", August 2026) would make [obj.lifetime]/5's values those of
  "acquiring a value representation", reading (a). Probes 1 and 2 now run in kijun (exit 0, as the compilers): the compiler versions are
  unchanged, so they were not rerun. Probes: `tests/unclear/intro-object-13-created-values.{1,2,3,4}.cpp`;
  `tests/run/operator-new-non-allocating-other-type.cpp`, `-zero-bytes.cpp`, `-array-new-value-init.cpp`, `-float-over-int.cpp`,
  `-int-over-double.cpp`, `-int-over-shorts.cpp`, `-int-over-static-array.cpp`, `-bool-over-byte.cpp`,
  `ub-operator-new-non-allocating-bool-invalid.cpp`; `later-operator-new-non-allocating-after-pseudo-destructor-read.cpp` (the entry below
  on the storage of an ended object), `eb-operator-new-non-allocating-int-over-padding-automatic.cpp` (S81; before, `later-repr-read-padding.cpp`), `operator-new-non-allocating-int-over-padding.cpp`, `-class-over-int.cpp` (S81).

### [new.delete.placement]/2: what does the non-allocating form do with the null pointer value?

- **Wording**: [new.delete.placement]/2: "Returns: ptr", "Intentionally performs no other action", with no precondition on `ptr`;
  [intro.object]/16: the invocation "implicitly creates objects in the returned region of storage". A placement new-expression whose
  non-allocating form returns null is undefined ([expr.new]/22), an explicit call is not covered. Readings: (a) the call returns the
  null pointer value and creates nothing (there is no region); (b) the call is undefined, the "returned region of storage" not
  existing (the S67 entry on zero objects asks the like for an empty set).
- **kijun**: (a) (MODEL.md 9.1's S70 [I]; `nonAllocCall` in `formal/Cxx/Eval/Machine.lean`), at run time and in constant evaluation:
  probes 1 and 2 exit 0.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0 at -O0 and -O2, the sanitizers reporting nothing; probe
  2 (a static_assert) accepted, exit 0.
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other and with kijun.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/new-delete-placement-2-null.{1,2}.cpp`;
  `tests/run/operator-new-non-allocating-null.cpp`, `constexpr-operator-new-non-allocating-call.cpp`.

### [intro.object]/16: can the objects an array of unsigned char implicitly creates when its lifetime begins be reached in the subset?

- **Wording**: [intro.object]/16: "an operation that begins the lifetime of an array of unsigned char or std::byte implicitly creates
  objects within the region of storage occupied by the array"; /13 creates them "if doing so would result in the program having
  defined behavior". For `W w{}; *static_cast<int*>(static_cast<void*>(w.c)) = 3;` the static_cast from `void*` of a pointer to the
  element `w.c[0]` gives a pointer to it ([expr.static.cast]/12: an implicitly created int would be nested within the array,
  [intro.object]/4, not pointer-interconvertible with the element, [basic.compound]/5). Readings: (a) as written: the pointer still
  points to the element, so the write is undefined under every choice (the element is not type-accessible through int, or ended its
  lifetime when an int was created over it, [basic.life]/2); (b) the created objects are meant to be reachable through such a pointer
  (as programs using buffers of unsigned char assume), which the draft gives only through `std::launder`, `std::memcpy`,
  `std::bit_cast` or a later non-allocating call.
- **kijun**: (a) (MODEL.md 9.4's S70 [I]: the empty set is chosen at the array's lifetime's beginning, since no operation in the
  subset reaches the created objects but the non-allocating call, which creates its own; Lemma A1's direction kept): probe 1 is
  undefined.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0 at -O0 and -O2, the sanitizers reporting nothing.
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other; their binaries cannot show (a).
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/intro-object-16-unsigned-char-array.1.cpp`;
  `tests/run/ub-type-access-unsigned-char-array-element-as-int.cpp`.

### [intro.object]/13, [basic.life]/3: does implicit object creation begin the lifetime of an implicit-lifetime aggregate's reference members and of its subobjects that are not of implicit-lifetime types?

- **Wording**: [intro.object]/13 "implicitly creates and starts the lifetime of zero or more objects of implicit-lifetime types",
  and its note: "Such operations do not start the lifetimes of subobjects of such objects that are not themselves of
  implicit-lifetime types"; [class.prop]/8 makes an aggregate whose destructor is not user-provided an implicit-lifetime class
  whatever its members (a member of a class with a user-provided destructor, of a polymorphic class, of reference type);
  [basic.life]/3: "The lifetime of a reference begins when its initialization is complete". The note is a note, and a reference is
  no subobject: readings: (a) the aggregate's lifetime begins, the lifetimes of those members (and of the references) do not, so
  an access to another member is defined and one to them undefined; (b) an object some of whose subobjects are outside their
  lifetime cannot be "created" in a way that "starts the lifetime" of the whole, so no such aggregate is ever created implicitly
  and every access through it is undefined; (c) for references, the reference member is "created" bound to nothing, and its use is
  silent.
- **kijun**: (a) (MODEL.md 9.1's S71 [D], 9.4's S71 [I]; `unbegunPaths`, `Alloc.unbegun` in `formal/Cxx/Eval/Machine.lean`): the
  outermost subobjects not of implicit-lifetime types and the reference members are not begun; an access to, a member function
  call or destructor call for, or a copy reading one is undefined ([basic.life]/3, /7, /8), until a placement new-expression
  creates the member ([intro.object]/2). Probes 1 and 2 exit 0, probe 3 undefined.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1 and 2 accepted, exit 0; probe 3 (a write to and read of the member
  of class type before its creation) accepted, exit 2, no report with `-fsanitize=address,undefined`; probe 4:
  `__builtin_is_implicit_lifetime` is true for the aggregate with a member of a class with a user-provided destructor and for one
  with a reference member, false for that class.
- **GCC** (16.2.0, same flags): the same for all four.
- Clang and GCC agree with each other and with kijun on everything a binary can show (probe 3's undefined behaviour cannot be
  observed); their builtins confirm that such aggregates are implicit-lifetime classes, against reading (b).
- **Status**: candidate Core issue (the note's normative basis and references; not on the CWG list read 2026-12-30). Probes:
  `tests/unclear/intro-object-13-unbegun-member.{1,2,3,4}.cpp`; `tests/run/implicit-object-non-implicit-lifetime-member*.cpp`,
  `implicit-object-reference-member.cpp`, `ub-implicit-object-non-implicit-lifetime-member-*.cpp`,
  `ub-implicit-object-reference-member-use.cpp`.

### [intro.object]/14, [expr.static.cast]/12: may "a suitable created object" be a subobject of an implicitly created object?

- **Wording**: [intro.object]/14: the operation "select[s] one of the implicitly-created objects whose address is the address of
  the start of the region of storage, and produce[s] a pointer value that points to that object"; /13 creates "objects of
  implicit-lifetime types" and starts the lifetimes of their implicit-lifetime subobjects (its note). For `void* p = operator
  new(sizeof(S)); unsigned* q = static_cast<unsigned*>(p); S* s = static_cast<S*>(p); *q = 7; s->b = 1; return s->a;` with `struct S
  { int a; int b; }`, the program is defined only if `p` points to `s.a`: then [expr.static.cast]/12 leaves `q` pointing to `s.a`
  (no object of a type similar to `unsigned` is pointer-interconvertible with it), an `int` accessed through `unsigned` by
  [basic.lval]/11, and gives `s` a pointer to the `S` (pointer-interconvertible); if `p` points to the `S`, `q` points to the `S`
  and `*q` is undefined. Readings: (a) a subobject of an implicitly created object is an "implicitly-created object" /14 may select;
  (b) only the objects /13 creates, the complete ones, are.
- **kijun**: (a) (MODEL.md 9.4's S71 [I]; the start of the storage designates, for each use, the object there its type gives,
  `resolveAt`, and the choice is revised to an `S` whose first member takes the `unsigned` written, `implicitRevise`): probes 1 and
  2 exit 0. With `int` for `unsigned` (probe 2) both readings agree (`int*` from a pointer to the `S` points to `s.a`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probes 1 and 2
  accepted, exit 0, no sanitizer report.
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other and with kijun; no binary can tell (a) from (b).
- **S73**: the same reading for a subobject of a subobject: the first element of an array member of an implicitly created class
  (`struct T { int a[2]; int c; }`: `*q = 4` through `int*` before an access through `T*`, probe 4) and the first element of the
  first element of an implicitly created array of arrays (`*q = 5` through `int*` before the array-to-pointer conversion of a
  glvalue of type `int[2]` at the start, probe 3): the objects at the start a pointer to it can point to are the object, those
  pointer-interconvertible with one of these and an array's first element, transitively (`startObjs` in
  `formal/Cxx/Eval/Machine.lean`; MODEL.md 9.1's S73 [D]). **Clang** and **GCC** (same versions, flags and builds): probes 3 and 4
  accepted, exit 0, no sanitizer report; kijun exit 0. They agree; no binary can tell the readings apart.
- **Status**: candidate Core issue (not on the CWG list read 2026-12-30; rechecked 2026-12-31, revision 121c). Probes:
  `tests/unclear/intro-object-14-subobject.{1,2,3,4}.cpp`; `tests/run/implicit-object-revision-counterpart.cpp`,
  `implicit-object-other-type-after-choice.cpp`, `implicit-object-decay-revised.cpp`, `implicit-object-revision-array-member.cpp`.

### [basic.indet]/2, [basic.fundamental]/7: is `char` an "unsigned ordinary character type" when its underlying type is `unsigned char`?

- **Wording**: [basic.indet]/2 lets an indeterminate or erroneous value "of unsigned ordinary character type" be carried
  through its listed uses; [basic.fundamental]/7 defines the "ordinary character types" (`char`, `signed char`, `unsigned
  char`) and says `char` "has an implementation-defined choice of `signed char` or `unsigned char` as its underlying type",
  but no paragraph says which ordinary character types are "unsigned". Readings: (a) `unsigned char` only (the one that is an
  unsigned integer type, /2); (b) `unsigned char`, and `char` where its underlying type is `unsigned char` (it then has that
  type's representation and range, /3).
- **kijun**: (b) (MODEL.md 9.1's S72 [I]; `Elab.ucharLike` in `formal/Cxx/Sema/Elab.lean`, `ucharLike` in `src/lang/sema.cpp` and
  `machine.cpp`). The policy's `char` is signed (`Target.charSigned`, DESIGN.md component 1), so no program of the subset can
  tell the readings apart today; `std::byte`, which /2 names beside them, is outside the subset.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`__builtin_bit_cast` of a padding byte to `char`, [bit.cast]/2's
  same phrase) rejected, `note: indeterminate value can only initialize an object of type 'unsigned char' or 'std::byte';
  'char' is invalid`; with `-funsigned-char` accepted: reading (b). Probe 2 (`unsigned char`) accepted either way.
- **GCC** (16.2.0, same flags): probe 1 rejected with and without `-funsigned-char` (`error: '__builtin_bit_cast' accessing
  uninitialized byte at offset 1`): reading (a). Probe 2 accepted either way.
- Probe 3, the run-time form, exits 0 with both compilers at -O0 and -O2, with and without `-funsigned-char`: no binary shows
  the difference. Clang agrees with kijun's reading, GCC does not.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/basic-indet-2-unsigned-char-type.{1,2,3}.cpp`.

### [basic.indet]/2, [stmt.return]/2: does a return statement of a function returning `unsigned char` initialize an object?

- **Wording**: /2's third bullet: an indeterminate or erroneous value "produced by the evaluation of the initialization
  expression when initializing an object of unsigned ordinary character type" initializes it so. [stmt.return]/2: the return
  statement "initializes the returned reference or prvalue result object of the (explicit or implicit) function call by
  copy-initialization from the operand"; [basic.lval]/5: "a prvalue that is used to compute the value of an operand of a
  built-in operator ... has no result object". Readings: (a) where the call's prvalue has a result object (`unsigned char d =
  f();`, a discarded call materialized, [expr.context]/2), the return initializes an object and carries the value, and where it
  has none (`f() + 1`, `(unsigned char)f()`) the return statement's operand produces it outside the bullets, undefined or
  erroneous at the return; (b) the return statement always initializes the call's result, so the call yields the value and its
  use decides.
- **kijun**: (b) (MODEL.md 9.1's S72 [I]; `Elab.convertTo`'s `carry` for the return statement, `noUnset` on an unmarked call's
  value in `formal/Cxx/Eval/Machine.lean`, mirrored in `src/lang/machine.cpp`): the two readings give the same outcome (undefined
  or erroneous) for every unmarked use of the call; they differ only in where it is reported and in `(unsigned char)f()` and
  `b ? f() : x` used to initialize an unsigned char, defined under (b).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1 and 2 accepted, exit 0 at -O0 and -O2 and under
  `-fsanitize=address,undefined`; under `-fsanitize=memory`: `WARNING: MemorySanitizer: use-of-uninitialized-value` from its
  eager check of returned values (`-fsanitize-memory-param-retval`, the default), none with
  `-fno-sanitize-memory-param-retval`. Probe 3 (constant evaluation) rejected, `static assertion expression is not an integral
  constant expression` (Clang rejects every read of an uninitialized object there; catalogue
  `constexpr-unsigned-char-indeterminate-use`).
- **GCC** (16.2.0, same flags): probes 1 and 2 accepted, exit 0 (also with sanitizers); probe 3 rejected, `non-constant
  condition for static assertion`.
- The binaries cannot tell the readings apart; MemorySanitizer's eager check is stricter than either reading.
- **Status**: candidate Core issue (not checked). Probes: `tests/unclear/basic-indet-2-return-statement.{1,2,3}.cpp`;
  `tests/run/indeterminate-unsigned-char-return.cpp`, `erroneous-unsigned-char-parameter.cpp`,
  `ub-indeterminate-unsigned-char-call-result.cpp`, `eb-unsigned-char-call-result.cpp`.

### [class.copy.ctor]/15, [basic.indet]/2: is the implicit copy of a trivially copyable class with an indeterminate `int` member undefined?

- **Wording**: [class.copy.ctor]/15: "The implicitly-defined copy/move constructor for a non-union class `X` performs a
  memberwise copy/move of its bases and members ... the base or member is direct-initialized with the corresponding base or
  member of x"; [basic.indet]/2 makes producing an indeterminate value of a type other than an unsigned ordinary character type
  undefined (an erroneous one erroneous). [class.copy.ctor]/16: a union's copy "copies the object representation". Readings:
  (a) the letter: copying a class whose `int` member holds an indeterminate value is undefined; (b) the copy of a trivially
  copyable class copies its object representation, as for a union, and carries the indeterminate value.
- **kijun**: (a) (MODEL.md 9.1's S72 [I]; `copyCells` in `formal/Cxx/Eval/Machine.lean`, the class copy of `readAt` in
  `src/lang/machine.cpp`): an indeterminate value in a member of another type than an unsigned ordinary character type is
  undefined, an erroneous one erroneous behavior (as before S72); unsigned char members and union members carry theirs; the
  machine does not tell trivial copies from others.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1 (CWG2264's example, automatic storage) and 2 (dynamic storage)
  exit 0 at -O0 and -O2, no report under `-fsanitize=address,undefined` nor `-fsanitize=memory`: the bytes are copied (b).
  Probes 3 and 4 (constant evaluation) rejected, `static assertion expression is not an integral constant expression` (a).
- **GCC** (16.2.0, same flags): probes 1 and 2 exit 0, no sanitizer report (b); probes 3 and 4 accepted (b; catalogue
  `constexpr-trivial-copy-indeterminate-member`).
- Clang's constant evaluator agrees with kijun; GCC's does not; both binaries copy the bytes.
- **Status**: CWG2264 ("Memberwise copying with indeterminate value", drafting; revision 121c, read 2026-12-30). Probes:
  `tests/unclear/class-copy-ctor-14-indeterminate-member.{1,...,4}.cpp`; `tests/run/ub-indeterminate-class-copy-int-member.cpp`.

### [conv.array]/1, [intro.object]/13, /14: which objects does the array-to-pointer conversion of a glvalue designating the start of storage an allocation function returned need, and does it take part in implicit object creation's choice?

- **Wording**: [conv.array]/1 (CWG3067, a C++26 DR): "If the result of E (possibly converted) is an object whose type is similar
  to the type of E, the result is a pointer to the first element of the array; otherwise, the behavior is undefined." For `using A
  = int[2]; A* pa = static_cast<A*>(operator new(8)); int* e = *pa; e[1] = 2;`, `pa` points to "a suitable created object"
  ([intro.object]/14) and `*pa` denotes the object it points to ([expr.unary.op]/1). Readings: (a) the conversion's undefined case
  is one of the program's behaviors /13 asks the created objects to make defined, so an object of type `int[2]` is at the start (an
  `int[2]` alone, or the first element of an array of `int[2]`) and `pa` points to it; (b) the conversion uses no object (it only
  forms a pointer from a glvalue that "represents the address"), so /13 is not constrained by it and the created objects can be an
  array of ints, `*pa` then designating an object of another type and the conversion undefined, or the choice is left to the later
  accesses through `e`. CWG3067's discussion is about `reinterpret_cast` and does not mention implicit object creation; nor does
  /13, whose example uses accesses. A second point: after an access through `int*` chose ints, is a later conversion of an `int[2]`
  glvalue at the start defined? Under (a) only where the ints used so far can be the first elements of an `int[2]` there (the
  earlier arithmetic used at most two elements; [intro.object]/10: an `int[2]` and an array of more ints cannot both be at one
  address unless nested), under (b) the question does not arise.
- **kijun**: (a) (MODEL.md 9.1's and 9.4's S73 [D] and [I]; `decayStart`, `decayChoose`, `kEmpty` in
  `formal/Cxx/Eval/Machine.lean`, comments naming [conv.array]/1): holding no object, the choice is the maximal array of `int[2]`
  and the result points to the first element of its first element (probe 1, exit 0); after the choice, the object of a type similar
  to `int[2]` at the start, the choice revised where only the start was used, and undefined where every set of implicitly created
  objects with such an object makes an earlier operation undefined (probe 2: `q[3]` before the conversion of an `int[2]` glvalue,
  undefined).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probes 1 and 2
  accepted, exit 0, no sanitizer report.
- **GCC** (16.2.0, same flags and builds): the same.
- Clang and GCC agree with each other; no binary can tell (a) from (b) (both give the expected value or nothing), and no constant
  evaluation can show it: implicit object creation by an allocation function call does not happen during constant evaluation
  ([intro.object]/16), and a `static_cast` from `void*` to a type not similar to the object's is not a core constant expression
  ([expr.const.core]/2).
- **Status**: candidate Core issue (the CWG list, revision 121c, read 2026-12-31: CWG3067, C++26, gives the wording; no issue on its
  interaction with implicit object creation). Probes: `tests/unclear/conv-array-1-implicit.{1,2}.cpp`;
  `tests/run/implicit-object-decay.cpp`, `ub-implicit-object-decay-after-arithmetic.cpp`.
- **S74**: kijun takes reading (a) at the start of a non-allocating call's region too ([intro.object]/16; MODEL.md 9.1's S74 [D], 9.4's
  S74 [I]; `viewDecay`): the empty set where the object the pointer argument points to, or one pointer-interconvertible with it
  ([expr.static.cast]/12, not an array's first element), is of a type similar to `int[2]`; otherwise the view's choice for `int[2]`, the
  maximal array of `int[2]` in the array of unsigned char providing storage (probe 3, exit 0), undefined where no object of `int[2]`
  can be created there (`tests/run/ub-operator-new-non-allocating-decay-too-small.cpp`). **Clang** and **GCC** (21.1.8, 16.2.0,
  `-std=c++2c -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined` through `asan-run`): probe 3 accepted, exit 0, no sanitizer
  report; they agree with each other, and no binary can tell the readings apart.

### [expr.dynamic.cast]/3, /4, /7, [basic.life]/7, /8: does a dynamic_cast whose result is its operand have undefined behavior for an operand that does not point to an object of its type within its lifetime?

- **Wording**: [expr.dynamic.cast]/3: "If the type of v is the same as T (ignoring cv-qualifications), the result is v
  (converted if necessary)"; /4: to a base class "the result is a pointer to the unique B subobject of the D object pointed to
  by v"; /5: "Otherwise, v shall be a pointer to or a glvalue of a polymorphic type"; /6 the null pointer value; /7: "If v has
  type 'pointer to cv U' and v does not point to an object whose type is similar to U and that is within its lifetime or within
  its period of construction or destruction, the behavior is undefined" (and its glvalue sentence). [basic.life]/7, /8 make the
  use of a pointer or glvalue to an object outside its lifetime "as the operand of a dynamic_cast" undefined, with no
  exception for /3 and /4. Readings: (a) /7 applies to every dynamic_cast (it does not say "Otherwise"; the annex's
  [ub:expr.dynamic.cast.pointer.lifetime] example is `dynamic_cast<B*>(bs+1)`, a cast to the operand's own class, called
  undefined); (b) /6 to /10 continue /5's "Otherwise", so /3 and /4 are undefined only by [basic.life]/7, /8 (an object outside
  its lifetime between its storage's allocation and its reuse or release), and a pointer to an object of another type, past the
  end, or into released storage gives its value (an invalid pointer value's use implementation-defined, [basic.compound]/6).
  The annex's description says "an object (of polymorphic type)", which neither reading needs.
- **kijun**: (a) (MODEL.md 9.1's S75 [I]; `dynOperand`, `dynLife` in `formal/Cxx/Eval/Machine.lean`, the comment naming
  [expr.dynamic.cast]/7, mirrored by `Machine::dynOperand` in `src/lang/machine.cpp`): probes 1, 3 and 4 are undefined, probe 2
  is ill-formed (the constant evaluation meets the undefined operation, [expr.const.core]/2).
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probes 1, 3, 4 accepted, exit 0 (a run cannot show
  undefined behavior); probe 2 accepted, exit 0: the constant evaluator does not check the operand of such a cast.
- **GCC** (g++ (GCC) 16.2.0, same flags): the same, probe 2 accepted.
- Clang and GCC agree with each other; their constant evaluators follow neither (a) nor (b)'s [basic.life]/7 (probe 2 is
  undefined under both readings: the object's lifetime ended and its storage was not reused when the cast ran).
- **Status**: /7 is CWG2861's resolution (CD7, accepted June 2024, "dynamic_cast on bad pointer value"), added "after paragraph
  6"; its rationale is that "base-to-derived casts and cross-casts need to inspect the vtable", its wording general, so the reach
  of /7 over /3 and /4 is a candidate Core issue (the CWG list, revision 121c, checked 2026-12-31: no issue on it); catalogue
  `constexpr-dynamic-cast-same-class-outside-lifetime` (Clang and GCC, 3 probes). Probes:
  `tests/unclear/expr-dynamic-cast-7-result-is-operand.{1,2,3,4}.cpp`; `tests/run/ub-dynamic-cast-same-class-*.cpp`,
  `ub-dynamic-cast-base-after-destructor.cpp`, `-deallocated`, `-before-construction` test kijun's reading.

### [basic.life]/8, [expr.typeid]/5: is typeid of a glvalue of a class type that is not polymorphic, referring to an object outside its lifetime, undefined?

- **Wording**: [basic.life]/8: before an object's lifetime has begun or after it ended, "using the properties of the glvalue that
  do not depend on its value is well-defined. The program has undefined behavior if: ... the glvalue is used as the operand of a
  dynamic_cast or as the operand of typeid"; [expr.typeid]/5: "When typeid is applied to an expression other than a glvalue of a
  polymorphic class type, the result refers to a std::type_info object representing the static type of the expression ... The
  expression is an unevaluated operand." Readings: (a) an unevaluated operand is not "used" in /8's sense (its value is never
  computed, and the result depends only on the static type, a property "that does not depend on its value"), so the typeid is
  defined; (b) /8's bullet names typeid without restriction, so it is undefined.
- **kijun**: (a) (MODEL.md 9.1's S75 [I]; `TExpr.typeInfo` evaluates nothing, unchanged since S34; `typeidClass`'s check is for
  the polymorphic case): probes 1 to 3 exit 0.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (run) accepted, exit 0; probes 2 and 3 (static_assert
  on a typeid of an object whose lifetime ended within the evaluation, by an explicit destructor call and by a delete-expression)
  accepted, exit 0: (a).
- **GCC** (g++ (GCC) 16.2.0, same flags): the same, (a).
- Clang and GCC agree with each other and with kijun's reading.
- **Status**: candidate Core issue (/8's bullet could say "a potentially-evaluated typeid"; no issue on it in the CWG list,
  revision 121c, checked 2026-12-31).
  Probes: `tests/unclear/basic-life-8-typeid-unevaluated.{1,2,3}.cpp`.

### [expr.const.core]/2: does the bullet on a dynamic_cast "on a glvalue that refers to an object whose dynamic type is constexpr-unknown" apply to a cast whose result is its operand?

- **Wording**: [expr.const.core]/2 excludes "a dynamic_cast or typeid expression on a glvalue that refers to an object whose
  dynamic type is constexpr-unknown"; [expr.dynamic.cast]/3, /4 give the operand (or its base class subobject) as the result,
  whatever the dynamic type. Readings: (a) by the letter, `dynamic_cast<S&>(s)` for a reference parameter `s` (its dynamic type
  constexpr-unknown, [expr.const.core]/9) is not a core constant expression; (b) the bullet is about the casts whose result
  depends on the dynamic type (/6 to /10's run-time check, typeid of a polymorphic glvalue), and /3, /4 are constant.
- **kijun**: (b) (MODEL.md 9.2's S75 [I]; `TExpr.dynCheck` is its operand to `constPtr`, `constPath`, `whyNot`:
  `Formal/CastLife.lean`'s `constPtr_dynCheck`, `whyNot_dynCheck`; S50's `dynUnknown` only for `TExpr.dynCast`,
  `TExpr.dynCastRef`, `TExpr.typeidDyn`): probes 1 and 2 exit 0.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probes 1 and 2 accepted, exit 0: (b).
- **GCC** (g++ (GCC) 16.2.0, same flags): the same, (b).
- Clang and GCC agree with each other and with kijun's reading, against the letter.
- **Status**: candidate Core issue; CWG2633 (open, "typeid of constexpr-unknown dynamic type") is about the bullet's typeid of a
  polymorphic glvalue (S50's entry), none about /3, /4 (revision 121c, checked 2026-12-31). Probes:
  `tests/unclear/expr-const-core-2-dynamic-cast-unknown-same-class.{1,2}.cpp`.

### [basic.life]/7, [expr.delete]/2, /3, [intro.object]/3: is an array delete expression undefined after a placement new-expression reused the storage of the array's elements?

- **Wording**: [basic.life]/7 makes a pointer to an object outside its lifetime "used as the operand of a delete-expression"
  undefined, but only "after the lifetime of an object has ended and before the storage which the object occupied is reused or
  released"; [expr.delete]/2 asks of an array delete expression's operand only that it be "a pointer value that resulted from a
  previous array new-expression" (its footnote: "the same as a pointer to the first element"), /3 that "the dynamic type of the
  object to be deleted" be similar to its static type. After `new (b) int(3)` in `b = new unsigned char[4]` the int is nested
  within the array, which provides storage for it ([intro.object]/3, /4) and stays within its lifetime, while the elements whose
  storage it occupies end theirs ([basic.life]/2); in `b = new char[4]` the array provides no storage (CWG2489, C++23, removed
  `char` from [intro.object]/13; /3 names unsigned char and std::byte), so the array's lifetime ends too. Readings for `delete[]
  b`: (a) the object to be deleted is the array, so for unsigned char it is defined (the pointer value is the new-expression's,
  the array within its lifetime, its elements without destructors), and for char undefined (/7's bullet applied to a pointer to
  an object whose storage was reused, S69's reading, or /3: the object at the address is an int); (b) /7 does not apply after the
  reuse and /2 holds for the pointer value, so both are defined; (c) the pointer points to the first element, whose lifetime
  ended, so both are undefined, the "common idiom" of [expr.new]'s note notwithstanding.
- **kijun**: (a) (MODEL.md 9.1's S75 [I]; `deleteArrayReuse` in `formal/Cxx/Eval/Machine.lean`, mirrored in
  `src/lang/machine.cpp`'s `TK::DeleteArray`): probes 1 and 3 exit 0, probe 2 is undefined. The same for an array whose elements are
  within their lifetimes, the objects a reuse ended all within them (a member array of unsigned char providing the storage):
  `tests/run/new-array-class-member-storage-placement.cpp`.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`; -O0, -O2, `-fsanitize=address,undefined` through `asan-run`):
  probes 1 to 3 accepted, exit 0, no sanitizer report (a run cannot tell the readings apart).
- **GCC** (g++ (GCC) 16.2.0, same flags): the same.
- Clang and GCC agree with each other; their binaries cannot show undefined behavior, so whether they follow (a), (b) or (c) is
  not observable.
- **Status**: candidate Core issue (the reach of [basic.life]/7 after a reuse; CWG2489 settled that an array of char provides no
  storage; no issue on the delete-expression in the CWG list, revision 121c, checked 2026-12-31). Probes:
  `tests/unclear/basic-life-7-delete-after-reuse.{1,2,3}.cpp`; `tests/run/new-array-unsigned-char-placement.cpp`,
  `ub-new-array-char-placement-delete.cpp`, `new-array-char-placement.cpp` test kijun's reading.

### [dcl.align]/1, /5, [basic.align]/1: what alignment does an alignment-specifier give a variable or a data member of reference type?

- **Wording**: [dcl.align]/1: "An alignment-specifier may be applied to a variable or to a class data member", and a variable is
  "introduced by the declaration of a reference other than a non-static data member or of an object" ([basic.pre]/5); /5: the
  alignment specified shall not be "less strict than the alignment that would be required for the entity being declared if all
  alignment-specifiers appertaining to that entity were omitted"; but alignment requirements are of object types ([basic.align]/1),
  a reference is no object and whether it requires storage is unspecified ([dcl.ref]/4). Readings: (a) allowed and without effect
  (a reference has no alignment requirement, so nothing is less strict); (b) it aligns the storage the implementation gives the
  reference, /5 against that storage's alignment (a pointer's); (c) ill-formed (CWG3024's suggested resolution).
- **kijun**: not decided: a variable or data member of reference type with an alignment-specifier stops (`Env.alignVar`, the
  data member path of `elabItems`; MODEL.md 9.1's S77 [D]; `tests/run/later-alignas-reference.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`alignas(16) int& r = g;`, a member `alignas(16) int& m;` of `struct
  S { char c; ... }`) accepted, prints `32 16 3` (the member aligned to 16, so `sizeof(S)` 32), exit 0; probe 2 (`alignas(1) int& r =
  g;`) rejected: "requested alignment is less than minimum alignment of 8 for type 'int &'" (reading (b)).
- **GCC** (16.2.0, same flags): probe 1 accepted, prints `32 16 3`, exit 0; probe 2 accepted, exit 0 (reading (a) or (b) without /5).
- Clang and GCC agree on probe 1 and differ on probe 2; kijun stops on both.
- **Status**: CWG3024 (open, "Alignment of references", read 2026-12-31, revision 121c), whose suggested resolution forbids it.
  Rechecked in S78 (2026-12-31): still revision 121c, CWG3024 still open; the compilers unchanged (21.1.8, 16.2.0), so the probes
  were not rerun and kijun keeps its stop. Rechecked in S79 (2026-12-31): still revision 121c, CWG3024 still open, compilers unchanged,
  probes not rerun; kijun keeps its stop. Rechecked in S80 (2026-12-31): still revision 121c (issues up to
  CWG3270), CWG3024 still open; compilers unchanged (21.1.8, 16.2.0), probes not rerun; kijun keeps its stop. Rechecked in S81
  (2026-12-31): still revision 121c (issues up to CWG3270), CWG3024 still open, compilers unchanged, probes not rerun; kijun keeps
  its stop. Rechecked in S82 (2027-01-01): still revision 121c (issues up to CWG3270), CWG3024 still open; compilers unchanged (21.1.8, 16.2.0), probes not rerun; kijun keeps its reading. Rechecked in S83 (2027-01-01): still revision 121c (issues up to CWG3270), CWG3024 still open; compilers unchanged, probes not rerun. Rechecked in S84 (2027-01-01): still revision 121c (issues up to CWG3270), CWG3024 still open; compilers unchanged, probes not rerun. Probes: `tests/unclear/dcl-align-1-reference.{1,2}.cpp`. Rechecked in S85 (2027-01-01): still revision 121c (issues up to CWG3270), CWG3024 still open; compilers unchanged (Clang 21.1.8, GCC 16.2.0), probes not rerun. Rechecked in S86 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Rechecked in S87 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Rechecked 2027-01-02 (S90): the CWG list is still revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, so the probes were not rerun. Rechecked 2027-01-02 (S91): still revision 121c, issues up to CWG3270, no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun.
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.
- Rechecked 2027-01-01 (S88): CWG list revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun. CWG3024 still open.
- Rechecked 2027-01-01 (S89): CWG list revision 121c, issues up to CWG3270 (CWG1701, CWG3024, CWG1634 open), no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun.

### [dcl.align]/4, /6: does a declaration whose only alignment-specifier is `alignas(0)` "have an alignment-specifier" for /6?

- **Wording**: /4: "The alignment requirement of an entity is the strictest nonzero alignment specified by its alignment-specifiers,
  if any; otherwise, the alignment-specifiers have no effect"; /6: "any non-defining declaration of that entity shall either specify
  equivalent alignment or have no alignment-specifier. Conversely, if any declaration of an entity has an alignment-specifier, every
  defining declaration of that entity shall specify an equivalent alignment". Readings: (a) `alignas(0)` is an alignment-specifier,
  so `struct alignas(0) T; struct T { int v; };` (probe 1) is ill-formed if the definition does not "specify an equivalent alignment"
  (what alignment does `alignas(0)` specify?), and `struct alignas(8) T { int v; }; struct alignas(0) T;` (probe 2) too; (b) one
  with no effect counts as absent: both well-formed.
- **kijun**: reading (b) (MODEL.md 9.1's S77 [I]; `Env.alignFwd`, `StaticInfo.aligned`, `Env.alignStaticRedecl` compare the
  alignments /4 gives, none for `alignas(0)`): probes 1 and 2 exit 0.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 rejected: "'alignas' must be specified on definition if it is
  specified on any declaration"; probe 2 accepted, exit 0.
- **GCC** (16.2.0, same flags): probe 1 accepted with a warning ("requested alignment '0' is not a positive power of 2"), exit 0;
  probe 2 accepted with a warning ("type attributes ignored after type is already defined"), exit 0.
- GCC agrees with kijun; Clang reads probe 1 as (a) and probe 2 as (b).
- **Status**: candidate Core issue; related: CWG2223 (drafting, "Multiple alignas specifiers") and CWG1617 (open, "alignas and
  non-defining declarations"), read 2026-12-31 (revision 121c), neither about `alignas(0)`. Probes: `tests/unclear/dcl-align-6-zero.{1,2}.cpp`.

### [dcl.align]/6: may two declarations of a class that are not definitions specify different alignments when the class is not defined?

- **Wording**: /6 relates non-defining declarations only to "the defining declaration of an entity" and defining declarations to
  "any declaration"; `struct alignas(8) S; struct alignas(16) S;` with no definition of `S` (probe 1) meets neither condition.
  Readings: (a) well-formed by the letter; (b) the declarations of one entity must agree (CWG2223's February 2017 notes: "the
  requirement for compatibility should apply to all declarations").
- **kijun**: reading (a), the letter (`Env.alignFwd` records each and compares at the definition, which then makes one of them
  ill-formed; MODEL.md 9.1's S77 [D]): probe 1 exits 0.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): rejected: "redeclaration has different alignment requirement (16 vs 8)".
- **GCC** (16.2.0, same flags): accepted, exit 0.
- GCC agrees with kijun, Clang follows reading (b).
- **Status**: CWG2223 (drafting, "Multiple alignas specifiers", read 2026-12-31, revision 121c) asks exactly this; CWG1617 (open)
  the same for `extern` variables. Probe: `tests/unclear/dcl-align-6-two-declarations.1.cpp`.

### [basic.stc.dynamic.general]/2, [expr.new]/20: what is the type of the alignment argument where no declaration of `std::align_val_t` precedes the new-expression?

- **Wording**: [expr.new]/20: "If the type of the allocated object has new-extended alignment, the next argument is the type's
  alignment, and has type `std::align_val_t`"; [basic.stc.dynamic.general]/2 declares `void* operator new(std::size_t,
  std::align_val_t);` implicitly in every translation unit, but "These implicit declarations introduce only the function names",
  and its note: "a new-expression ... that refers to one of these functions without importing or including the header <new> ...
  is well-formed. However, referring to ... `std::align_val_t` is ill-formed unless a standard library declaration ... of that
  name precedes". Silent on the entity: the argument and the implicit declarations' parameter have a type that nothing in the
  translation unit declares. Readings: (a) it is the library's enumeration of [new.syn] (`enum class align_val_t : size_t {}`),
  an entity that exists without a declaration reachable from the program (as `std::size_t`'s type, `unsigned long` here, does
  without one); (b) the aligned forms cannot be called without <new> (no declared type for overload resolution to convert to),
  against the note.
- **kijun**: (a), without a type: the alignment argument is synthesized as the literal of its value (`alignArgLit`), and without
  <new> the implicit declaration of `operator new(std::size_t, std::align_val_t)` (`none`) is selected by its shape, not by
  overload resolution, which needs no type (MODEL.md 3's S78 [D]; `.newE`, `.newArr` in `formal/Cxx/Sema/Elab.lean`); the
  program still cannot name `std::align_val_t` (S67's `implicitAllocParams`, unchanged).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted with no diagnostic, exit 0; its object file calls
  `_ZnwmSt11align_val_t`, `_ZdlPvmSt11align_val_t`, `_ZnamSt11align_val_t` and `_ZdaPvSt11align_val_t` (the library's
  `std::align_val_t`, reading (a)).
- **GCC** (16.2.0, same flags): the same (also `_ZdlPvSt11align_val_t`, its exception path), exit 0.
- Clang and GCC agree with each other and with kijun.
- **Status**: candidate Core issue (wording only: the note settles well-formedness; not on the CWG list, revision 121c, read
  2026-12-31). Probe: `tests/unclear/basic-stc-dynamic-general-2-align-val-t.1.cpp`; run tests
  `tests/run/new-extended-alignment.cpp`, `tests/run/new-extended-alignment-array.cpp`.

### [expr.delete]/9: which type is "the type" of "If the type has new-extended alignment" for a delete through a class with a virtual destructor?

- **Wording**: /9: "If the type has new-extended alignment, a function with a parameter of type `std::align_val_t` is preferred";
  "the type" has no antecedent in /9: /8 names `T`, the class the operand points to, and /10 "the alignment of the type of the
  deleted object", the most derived object for a virtual destructor; /8's first bullet: "the deallocation function is the one
  selected at the point of definition of the dynamic type's virtual destructor", which [class.dtor]/15 determines "as if for the
  expression `delete this` appearing in a non-virtual destructor of the destructor's class". Readings: (a) the static type `T`;
  (b) the type of the deleted object. They differ only where the static type is a base class of the dynamic type, which /3 makes
  undefined unless the destructor is virtual, and then /8's first bullet makes the selection the dynamic type's destructor's,
  whose `this` has the dynamic type: both readings give the dynamic type there.
- **kijun**: the type of `*this` for the selection at a virtual destructor (`ClassInfo.vdealloc`, decided at the class's closing
  brace, `Program.vdeallocs`, the machine taking the most derived object's class), otherwise the operand's static type
  (`Env.usualDealloc`); MODEL.md 9.1's S78 [D].
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, the global functions replaced): probe 1 (`B` without new-extended alignment and
  `D : B` aligned to 32; `C` aligned to 32 and `E : C` to 64, both with virtual destructors) prints `new 32 32`, `delete 32 32`,
  `new 64 64`, `delete 64 64`, exit 0: the dynamic type's sized aligned function.
- **GCC** (16.2.0, same flags): the same.
- Clang and GCC agree with each other and with kijun (`tests/run/new-extended-alignment-virtual-destructor.cpp`).
- **Status**: candidate Core issue (wording; the CWG list, revision 121c, read 2026-12-31: CWG2805, open, is about ambiguous
  class-scope deallocation functions, not this). Probe: `tests/unclear/expr-delete-9-new-extended-type.1.cpp`.

### [dcl.pre]/4, [stmt.pre]/1: what does the attribute-specifier-seq at the start of a condition-declaration appertain to?

- **Wording**: [stmt.pre]/1's grammar gives a condition-declaration "attribute-specifier-seq_opt decl-specifier-seq declarator
  brace-or-equal-initializer", and its sentence "The optional attribute-specifier-seq appertains to the respective statement" is about
  the statements' own attribute-specifier-seqs; [dcl.pre]/4 says "The attribute-specifier-seq appertains to each of the entities declared
  by the declarators of the init-declarator-list" of a simple-declaration only, its note "In the declaration for an entity, attributes
  appertaining to that entity can appear at the start of the declaration and after the declarator-id". Nothing says it of a
  condition-declaration. Readings: (a) it appertains to the decision variable, as [dcl.pre]/4's for a simple-declaration and the note;
  (b) nothing appertains it to anything, so [dcl.align]/1 (an alignment-specifier "may be applied to a variable") is never met and its
  meaning is undefined by omission.
- **kijun**: (a), MODEL.md 14's S79 [I] (`condDeclaration` in Parser.lean, C++ `condDeclaration`: the leading alignment-specifiers joined with
  those after the declarator-id, `withAligns`, then [dcl.align]/2 to /5 as for any variable, the storage aligned by `Program.objAligns`);
  `tests/run/alignas-condition.cpp`, catalogue probes `alignas-less-strict.4.sem.cpp`, `alignas-type-appertainment.5.sem.cpp`.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`if (alignas(64) int i = 1)`, and in `while`, `for`, `switch` and after the
  declarator-id, printing each variable's address modulo its alignment) accepted, prints `0 0 0 0 0`, exit 1, at -O0 and -O2 (reading (a));
  `if (alignas(1) int i = 1)` rejected, "requested alignment is less than minimum alignment of 4 for type 'int'" ([dcl.align]/5 applied).
- **GCC** (16.2.0, same flags): probe 1 accepted, prints `0 0 0 0 0`, exit 1, at -O0 and -O2 (reading (a)); `if (alignas(1) int i = 1)`
  accepted (as for any variable, catalogue `alignas-less-strict`).
- Clang and GCC agree with each other and with kijun's reading.
- **Status**: candidate Core issue (a sentence for condition-declarations, or [dcl.pre]/4 worded for any declaration with a leading
  attribute-specifier-seq); no CWG issue found in revision 121c (2026-12-31). Probe: `tests/unclear/dcl-pre-4-condition-attributes.1.cpp`.

### [stmt.pre]/4: does "The declarator shall not specify ... an array" forbid a condition-declaration of an array type through a typedef-name?

- **Wording**: "The declarator shall not specify a function or an array." With `typedef int A[2];`, in `if (A a = {1, 2})` the declarator
  `a` specifies neither; the type comes from the decl-specifier-seq ([dcl.meaning.general]: the declarator modifies the type the
  decl-specifier-seq determines). Readings: (a) only a declarator with an array declarator (`int a[2] = ...`) is forbidden, so the
  typedef form is well-formed (its value: the array converted to a pointer and to bool, true, [conv.array], [conv.bool]); (b) "specify"
  means the declared entity's type, so it is ill-formed too.
- **kijun**: not decided: an array declarator is ill-formed ([stmt.pre]/4; `tests/run/ill-cond-decl-array.cpp`), the typedef form stops
  ("a condition-declaration of an array type through a typedef-name is not in the reference yet", `condDeclaration` in both parsers).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 rejected, "an array type is not allowed here" (reading (b)).
- **GCC** (16.2.0, same flags): probe 1 accepted, exit 2 (reading (a)).
- Clang and GCC differ; kijun stops.
- **Status**: candidate Core issue; no CWG issue found in revision 121c (2026-12-31; CWG3083 removed a redundant restriction of
  for-range-declarations, not this). Rechecked in S80 (2026-12-31): still revision 121c, now with issues up to CWG3270; the issues on
  [stmt.pre] are CWG3083, CWG3085 and CWG3132 (C++26), none about it; kijun keeps its stop. Probe:
  `tests/unclear/stmt-pre-4-condition-typedef-array.1.cpp`.
- **S93** (2027-01-02): the same question for a function type through a typedef-name, reachable since type aliases of function
  types entered the subset (`typedef int F(int); ... if (F f = g)`): under reading (a) the declarator specifies no function and
  the rule that forbids it is another (the declaration of a function has no initializer; this file's [dcl.fct]/19 entry); under
  (b) [stmt.pre]/4 forbids it. kijun: not decided, a stop ("a condition-declaration of a function type through a typedef-name is
  not in the reference yet", `condDeclaration` in both parsers; `tests/unclear/stmt-pre-4-condition-typedef-array.2.cpp`; both compilers reject it, so it is no `later-` program). Clang 21.1.8 rejects
  probe 2, "a function type is not allowed here" (reading (b)); GCC 16.2.0 rejects it, "function 'int f(int)' is initialized like
  a variable" (reading (a) with the other rule); they agree the program is ill-formed. Probe:
  `tests/unclear/stmt-pre-4-condition-typedef-array.2.cpp`. CWG list rechecked: revision 121c, issues up to CWG3270, none on it.


### [conv.lval]/3, [expr.assign]/2, [basic.lval]/11: what value does a glvalue of type `char` or `unsigned char` read of, and write to, an object of another type?

- **Wording**: [basic.lval]/11 makes every object type-accessible through "a char, unsigned char, or std::byte type"; a pointer to
  `unsigned char` converted from `void*` still points to the object ([expr.static.cast]/12). [conv.lval]/3.4 (CWG2901): "Let V be the
  value contained in the object. The prvalue result is the value of type T congruent ([basic.fundamental]) to V if T is an integer
  type"; [expr.assign]/2: the object's value is replaced "with the value congruent to V if the object is of integer type ... V
  otherwise". CWG2901's own note: "Any concerns about accesses to the object representation are handled in the context of P1839", which
  the draft does not have (no sentence lets a pointer to `unsigned char` designate a byte of an object's representation). Readings: (a)
  as written: a read gives the value congruent to the object's value, a write replaces the object's whole value (`int x = 257; *(unsigned
  char*)&x = 0;` makes `x` 0), and for a floating-point, `bool` or class object, whose value has no congruent integer (1.5f) or whose
  congruence is not defined, the rule gives nothing; (b) the access reads and writes byte 0 of the object representation (P1839's
  direction, what implementations do).
- **kijun**: reads by (a) where (a) gives a value and (b) where it does not: the value of byte 0 of the object representation by the
  policy's encodings (MODEL.md 9.1's S80 [I]; `reprRead`, `byteAt` in `formal/Cxx/Eval/Machine.lean`), which for an integer or enumeration
  object is the congruent value under the policy's byte order (`Formal/ObjRepr.lean`'s `encode_byte0`, `byteValue_congruent`), so the two
  readings agree there; a floating-point, `bool`, class or array object reads byte 0 ([I]). Writes stop (`reprWriteStop`): the readings give
  different values for every object wider than a byte.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`1.0f` read through unsigned char) accepted, exit 0 (byte 0 of 0x3f800000;
  (a) would give 1); probe 2 (byte 0 of 257 written 0) accepted, exit 0: `x == 256` (reading (b)); -O0, -O2, the sanitizers reporting nothing.
  Probe 3 (the read in a static_assert) rejected: "static assertion expression is not an integral constant expression" (the cast from
  `void*`, [expr.const.core]/2, before any read).
- **GCC** (16.2.0, same flags): the same; probe 3 rejected: "non-constant condition for static assertion".
- Clang and GCC agree with each other and with reading (b); kijun agrees with them on reads and stops on writes. Run tests:
  `tests/run/type-access-int-as-unsigned-char.cpp`, `repr-read-*.cpp`; `later-repr-write-int.cpp`.
- **S81**: a byte that holds bit-field bits or padding (an empty class's, a union's without an active member) reads by the same [I], its
  bits from the bit-fields' cells and the padding state (the entries below); writes still stop. Rechecked in S81 (2026-12-31): no P1839
  wording, CWG list unchanged.
- **Status**: candidate Core issue (the congruence bullets of CWG2901, CD7, applied to char access; P1839 not adopted). CWG list read
  2026-12-31 (revision 121c, dated 2026-12-10, issues up to CWG3270): no issue on it; related CWG350 (open, signed char and object
  representations), CWG1701 (open, "Array vs sequence in object representation"). Rechecked in S82 (2027-01-01): still revision 121c (issues up to CWG3270), no issue on char access, no P1839 wording for [expr.assign]/2 (CWG350, CWG1701 open); compilers unchanged (21.1.8, 16.2.0), probes not rerun; kijun keeps its reading. Rechecked in S83 (2027-01-01): still revision 121c (issues up to CWG3270), no P1839 wording for [expr.assign]/2; compilers unchanged, probes not rerun. Rechecked in S84 (2027-01-01): still revision 121c (issues up to CWG3270), no P1839 wording for [expr.assign]/2; compilers unchanged, probes not rerun. Probes: `tests/unclear/conv-lval-3-char-access.{1,2,3}.cpp`. Rechecked in S85 (2027-01-01): still revision 121c (issues up to CWG3270), no P1839 wording in the tracked draft; compilers unchanged (Clang 21.1.8, GCC 16.2.0), probes not rerun. Rechecked in S86 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Rechecked in S87 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Rechecked 2027-01-02 (S90): the CWG list is still revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, so the probes were not rerun. Rechecked 2027-01-02 (S91): still revision 121c, issues up to CWG3270, no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun.
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.
- Rechecked 2027-01-01 (S88): CWG list revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun. P1839 not in the tracked draft.
- Rechecked 2027-01-01 (S89): CWG list revision 121c, issues up to CWG3270 (CWG1701, CWG3024, CWG1634 open), no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun.

### [basic.life]/2, [intro.object]/3, /4: do the elements of an array of unsigned char providing storage for an object end their lifetimes, and may they be read then?

- **Wording**: [basic.life]/2: the lifetime of an object o ends when its storage "is reused by an object that is not nested within o";
  [intro.object]/4 nests an object within the array of unsigned char that provides storage for it ([intro.object]/3), not within the
  array's elements; [intro.object]/3's note: "the lifetime of that object ends because its storage was reused" (of an object the portion
  of the array provided storage for before). For `W w{}; new (w.c) int(3); return w.c[0];` the int is not nested within `w.c[0]`, so the
  element's lifetime ends, and [basic.life]/8's limited uses apply only "before the storage which the object occupied is reused". Readings:
  (a) the element is outside its lifetime and its read is undefined (as any access to an object whose storage was reused); (b) the
  element's glvalue reads byte 0 of the int's object representation (P1839's direction, not in the draft).
- **kijun**: (a) (MODEL.md 9.1's S80 [I]; `checkEnded` in `formal/Cxx/Eval/Machine.lean`, comment naming [basic.life]/2, /8): the read is
  undefined (`tests/run/ub-storage-reuse-unsigned-char-representation.cpp`; before S80 a stop). The array itself keeps its lifetime.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0 (the element reads 3, the int's byte 0) at -O0 and -O2, the
  sanitizers reporting nothing; probe 2 (constant evaluation) rejected: "static assertion expression is not an integral constant
  expression" (the placement new-expression).
- **GCC** (16.2.0, same flags): the same; probe 2 rejected: "non-constant condition for static assertion".
- Clang and GCC agree with each other and with reading (b) at run time; kijun takes the letter (a). No binary can show undefined behavior.
- **Status**: candidate Core issue (P1839). CWG list read 2026-12-31 (revision 121c): no issue; related CWG2489 (C++23, char arrays do not
  provide storage), CWG1701 (open). Probes: `tests/unclear/basic-life-2-char-array-elements.{1,2}.cpp`.

### [basic.life]/2, [intro.object]/13, [basic.indet]/1: what bytes does the storage of an object whose lifetime ended hold?

- **Wording**: [basic.indet]/1 gives the bytes of storage values only when storage "is obtained"; no rule says what the bytes hold after an
  object's lifetime ends by a destructor or pseudo-destructor call ([basic.life]/2) while the storage stays allocated, nor whether ending a
  lifetime changes them. For `int x = 1; x.~I(); int* q = static_cast<int*>(operator new(sizeof(int), &x)); return *q - 1;` the int
  implicit object creation creates there (it transparently replaces `x`, [basic.life]/9) would by reading (a) of the entry above on created
  values have the value of the storage's bytes. Readings: (a) the bytes keep their values (the int reads 1); (b) they are indeterminate (or
  unspecified) once the lifetime ended (the read is undefined, or unspecified).
- **kijun**: not decided (MODEL.md 9.1's S80 [I]; `regionLeaves`, `createdCells` in `formal/Cxx/Eval/Machine.lean`): only objects within
  their lifetime give bytes, so the created int's value is not known and its read stops (`tests/run/later-operator-new-non-allocating-after-pseudo-destructor-read.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0 at -O0 and -O2 (the bytes kept), the sanitizers reporting nothing.
- **GCC** (16.2.0, same flags): accepted; exit 0 at -O0, exit 255 at -O2 (the int reads 0: GCC treats the storage of the ended object as
  dead, reading (b)), the sanitizers reporting nothing.
- Clang and GCC disagree with each other at -O2; kijun stops.
- **S81**: the same question for padding in storage a placement new-expression reused (`new (&e) E;` for an `E e;` with static storage
  duration: the storage is not obtained, so [basic.indet]/1 gives the new object's padding no initial value, and its bytes were the old
  object's): kijun not decided, the byte's read stops (`tests/run/later-repr-read-padding-reused-storage.cpp`; `reuseAt` marks the reused
  range's padding not known, `setPads` in `formal/Cxx/Eval/Machine.lean`); also for an object of a class type created over an ended
  object's storage (`tests/run/later-operator-new-non-allocating-class-over-ended-storage.cpp`). Probe 2: **Clang** 21.1.8 and **GCC**
  16.2.0 (`-std=c++2c -pedantic-errors`, -O0, -O2) accepted, exit 0 (the old byte, zero). Rechecked in S81 (2026-12-31): the CWG list is
  still revision 121c (dated 2026-12-10), issues up to CWG3270, no issue on it (CWG2821, review, "Lifetime, zero-initialization, and
  dynamic initialization", is about when a statically zero-initialized variable's lifetime begins); kijun keeps the stop.
- **S87**: the same question for a union's bytes the old member held and the new member, which [class.union.general]/5 creates by an
  assignment, does not cover: `u.e = E()` while `u.i` is active covers byte 0 only; bytes 1 to 3 were `i`'s, an object whose lifetime ended.
  kijun: not decided, not known (`switchPads` in `formal/Cxx/Eval/Machine.lean`, the old member's bytes opaque; a byte of the union outside
  both members keeps its state); reachable only through another member created over them (`u.p` of `P { char c; E e; short s; }`, its
  padding byte 1, `tests/run/later-union-pad-old-member-beyond-new.cpp`), by pointer arithmetic (CWG1701's stop) or by a copy (S87's
  stop), and the stop's message is the generic one (a reason per not-known range stays in Next). Probe 3: **Clang** 21.1.8 and **GCC**
  16.2.0 (`-std=c++2c -pedantic-errors`, -O0, -O2, `-fsanitize=address,undefined`) exit 9 (the byte keeps `i`'s 2), no sanitizer report.
- **Status**: candidate Core issue. CWG list read 2026-12-31 (revision 121c): no issue; related CWG3219 (open, acquiring value representations
  and indeterminate values), CWG2960 (open, discontiguous object lifetime). Rechecked in S82 (2027-01-01): still revision 121c (issues up to CWG3270), no issue on the bytes of ended storage or padding in reused storage (CWG3219, CWG2960 open); not decided; compilers unchanged (21.1.8, 16.2.0), probes not rerun; kijun keeps its reading. Rechecked in S83 (2027-01-01): still revision 121c (issues up to CWG3270), CWG3219 and CWG2960 still open; not decided; compilers unchanged, probes not rerun. Rechecked in S84 (2027-01-01): still revision 121c (issues up to CWG3270), CWG3219 and CWG2960 still open; not decided. S84 probed it again for the padding of a created class: an S created where an S whose lifetime an explicit destructor call ended is (S76's exact object), then an unsigned char over its padding byte (`tests/run/later-operator-new-non-allocating-class-padding-over-ended-object.cpp`): Clang 21.1.8 and GCC 16.2.0 exit 7 at -O0 and -O2 (the byte read 0, the old padding), no sanitizer report; kijun stops (the root's padding state not known after the end of a lifetime, `padKnown`). Probes: `tests/unclear/basic-life-2-ended-storage-bytes.{1,2,3}.cpp`. Rechecked in S85 (2027-01-01): still revision 121c (issues up to CWG3270), no issue on the bytes of ended storage or padding in reused storage, still not decided; compilers unchanged (Clang 21.1.8, GCC 16.2.0), probes not rerun. Rechecked in S86 (2027-01-01): still revision 121c (issues up to CWG3270), no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun. Rechecked in S87 (2027-01-01): still revision 121c (issues up to CWG3270), no change (CWG2675, open, on start_lifetime_as, placement new and active union members, and CWG1404, open, on object reallocation in unions, are related and silent on the bytes); compilers unchanged, probe 3 new. Rechecked 2027-01-02 (S90): the CWG list is still revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, so the probes were not rerun. Rechecked 2027-01-02 (S91): still revision 121c, issues up to CWG3270, no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun.
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.
- **S88**: a copy from a source whose padding state the machine does not know for this reason (a pseudo-destructor call ended a member of its complete object) gives the destination's union bytes not known too (`tests/run/later-union-pad-copy-unknown-source.cpp`; Clang 21.1.8 and GCC 16.2.0 exit 8). Rechecked 2027-01-01 (S88): CWG list revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun.
- Rechecked 2027-01-01 (S89): CWG list revision 121c, issues up to CWG3270, no change; compilers unchanged, probes not rerun.

### [basic.start.static]/2, [basic.indet]/1: what are the padding bits of a constant-initialized object with static storage duration?

- **Wording**: [basic.start.static]/2 (since CWG2026): "If constant initialization is not performed, a variable with static storage
  duration ... is zero-initialized", so a constant-initialized variable (`B b{5};` for `struct B { unsigned a : 3; };`) is not
  zero-initialized, and its initialization by a constant expression gives its members values, not its padding bits; [basic.indet]/1
  gives initial values only to storage of automatic and dynamic storage duration, and its note says "Objects with static or thread storage
  duration are zero-initialized, see [basic.start.static]". Readings: (a) the padding bits are zero (the note, and "Together,
  zero-initialization and constant initialization are called static initialization"); (b) the draft gives them no value (unspecified).
- **kijun**: (a) (MODEL.md 9.1's S81 [I]; `Alloc.pad`, set to zero for every object with static storage duration in `run`,
  `formal/Cxx/Eval/Machine.lean`, comment naming [basic.start.static]/2): byte 0 of `b` reads 5 (`tests/run/repr-read-bit-field.cpp`,
  `repr-read-empty-class.cpp`, `repr-read-union-no-active-member.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 5 at -O0 and -O2; probe 2 (`__builtin_bit_cast` of a
  constexpr `B` to `unsigned` in a static_assert) rejected, "static assertion expression is not an integral constant expression".
- **GCC** (16.2.0, same flags): probe 1 exit 5 at -O0 and -O2; probe 2 rejected, "non-constant condition for static assertion".
- Clang and GCC agree with each other and with reading (a) at run time; probe 2 cannot tell the readings apart ([bit.cast]/2 makes a
  result bit from a padding bit indeterminate whatever it holds).
- **Status**: candidate Core issue. CWG list read 2026-12-31 (revision 121c, issues up to CWG3270): no issue; related CWG2026 (CD4, the
  change that made zero-initialization conditional), CWG2253 (CD5, unnamed bit-fields are padding, zeroed by zero-initialization).
  Probes: `tests/unclear/basic-start-static-2-constant-padding.{1,2}.cpp`.

### [basic.indet]/1: does initializing an object's members initialize its padding bits?

- **Wording**: [basic.indet]/1: "If no initialization is performed for an object (including subobjects), such a byte retains its initial
  value until that value is replaced"; an aggregate initialization initializes each element ([dcl.init.aggr]/5) and nothing initializes
  padding but zero-initialization ([dcl.init.general]/5: "its padding bits are initialized to zero bits"). Readings: (a) a padding byte
  of an object whose members were initialized retains the storage's initial value (erroneous for automatic storage duration,
  indeterminate for dynamic), since no initialization of it was performed; (b) initialization was performed "for the object", so the
  byte has no initial value left and its value is unspecified.
- **kijun**: (a) (MODEL.md 9.1's S81 [D] and [I]; `Alloc.pad`, `Alloc.pads`, `padAt` in `formal/Cxx/Eval/Machine.lean`, comments
  naming [basic.indet]/1): byte 0 of an automatic `B b{5}` holds 5 in its value bits and erroneous padding bits, so its value is
  erroneous (`tests/run/eb-repr-read-bit-field-automatic.cpp`); of a `new B{5}` indeterminate (`ub-repr-read-bit-field-new-char.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 5 at -O0 and -O2.
- **GCC** (16.2.0, same flags): probe 1 accepted, exit 181 at -O0 (the padding bits hold the stack's), exit 5 at -O2.
- Clang and GCC agree with reading (a) (GCC -O0 shows bits that are not the bit-field's; an erroneous value may be anything, though
  [basic.indet]/1 says it is "determined by the implementation independently of the state of the program", which GCC's stack bits are
  not: GCC 16 does not implement that sentence at -O0). kijun takes (a).
- **S83**: the forms of constructors, read through an `unsigned char` created over the padding byte after the first member
  (`operator new(1, &t.s.a + 1)`): a member no mem-initializer names, default-initialized (`T() {}`,
  `tests/run/eb-repr-read-padding-meminit-default-init.cpp`), and `s()` for a class whose default constructor is user-provided
  (`eb-repr-read-padding-meminit-user-constructor.cpp`, [dcl.init.general]/8: no zero-initialization) keep the erroneous padding under
  (a); Clang 21.1.8 exits 134 at -O0 (the stack's bits) and 7 at -O2, GCC 16.2.0 7 at both, no sanitizer report. `s()` for a class whose
  default constructor is not user-provided zero-initializes it (/5, /8), padding zero, in every compiler and in kijun
  (`repr-read-padding-meminit-value-init.cpp`, `-base-value-init`, `-virtual-base-value-init`, `-base-defaulted`, `-array-value-init`,
  `-aggregate-user-member`, `-value-init-dynamic`: exit 7 everywhere), which S83 marks in semantic analysis (MODEL.md 9.1's S83 [D],
  `TExpr.padding true`).
- **Status**: candidate Core issue. CWG list read 2026-12-31 (revision 121c): no issue; related CWG3219 (open, "Acquiring value
  representations and indeterminate or erroneous values"). Rechecked in S83 (2027-01-01): still revision 121c (issues up to CWG3270),
  CWG3219 open. Probe: `tests/unclear/basic-indet-1-initialized-padding.1.cpp`, and S83's `tests/run/eb-repr-read-padding-meminit-*.cpp`.
- **S85**: the same forms through the constant mode's folded forms (an automatic constexpr object initialized by a user-provided
  constexpr constructor, by `return S{{}, 2};`, by `e{}` of a union's empty member; `tests/run/eb-repr-read-padding-folded-*.cpp`) keep the
  erroneous padding under (a), as their run-time forms do; Clang 21.1.8 exits 7 at -O0 and -O2 (a constant image), GCC 16.2.0 the stack's
  byte at -O0 for the last two (8, 86), 7 at -O2. See the [dcl.constexpr]/4 entry; rechecked 2027-01-01 (revision 121c, CWG3219 open).

### [dcl.init.list]/3, [dcl.init.aggr]/6, [dcl.init.general]/8: are the padding bits of `B b{}` zero, as those of `B b = B();` are?

- **Wording**: for an aggregate `B`, `B b{}` is aggregate initialization ([dcl.init.list]/3.4: the aggregate bullet comes before
  "if the initializer list has no elements and T is a class type with a default constructor, the object is value-initialized"), each
  member copy-initialized from `{}` ([dcl.init.aggr]/5), which zero-initializes the members, not the aggregate's padding; `B b = B();`
  is value-initialization, which zero-initializes the object ([dcl.init.general]/9), padding bits included (/5). Readings: (a) as
  written, `B b{}`'s padding keeps the storage's initial value (erroneous for automatic storage duration); (b) the two forms are meant
  alike (implementations zero both).
- **kijun**: (a) (MODEL.md 9.1's S81 [I]; `trickPad` in `formal/Cxx/Eval/Machine.lean`; semantic analysis marks
  value-initialization's zero-initialization, since S83 every one with `TExpr.padding true`, `Elab.markZero`, S81 `.valueInit`'s alone):
  `tests/run/eb-repr-read-bit-field-braced.cpp` (erroneous), `repr-read-bit-field-value-init.cpp`, `repr-read-bit-field-new-value-init.cpp`
  (zero). (The heading cited [dcl.init.aggr]/5 and [dcl.init.general]/9 before S83; this draft numbers them /6 and /8.)
- **S83**: the same two forms in a mem-initializer: `T() : s{} {}` for an aggregate `S` is aggregate initialization, its padding erroneous
  under (a) (`tests/run/eb-repr-read-padding-meminit-aggregate-init.cpp`; Clang 21.1.8 exits 134 at -O0, 7 at -O2, GCC 16.2.0 7 at both),
  `T() : s() {}` value-initialization, zero (`repr-read-padding-meminit-value-init.cpp`, 7 everywhere); likewise `m{}` and `m()` of an
  aggregate with a member whose default constructor is user-provided (`eb-repr-read-padding-meminit-aggregate-user-member.cpp`: Clang -O0
  134; `repr-read-padding-meminit-aggregate-user-member.cpp`: 7), and the later elements of `new S[3]{S{1, 2}}`, copy-initialized from `{}`,
  whose padding keeps the new storage's indeterminate bits (`ub-repr-read-padding-new-array-later-element.cpp`; both compilers 7 at -O0
  and -O2). A class that is not an aggregate with a default constructor that is not user-provided, copy- or direct-initialized from `{}`,
  is value-initialized ([dcl.init.list]/3.5), its padding zero (`repr-read-padding-aggregate-element-non-aggregate.cpp`,
  `-meminit-braced-non-aggregate.cpp`, `-dmi-braced-non-aggregate.cpp`: 7 everywhere).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (both forms after the stack was filled with 0xff) accepted, exit 0 at -O0 and
  -O2: both zero; probe 2 (constant evaluation, `__builtin_bit_cast`) rejected at the value-initialized form already, "static assertion
  expression is not an integral constant expression".
- **GCC** (16.2.0, same flags): probe 1 exit 0 at -O0 and -O2; probe 2 rejected likewise, "non-constant condition for static assertion".
- Clang and GCC agree with each other; their zeros are allowed under (a) (an erroneous value may be zero); probe 2 cannot tell the
  readings apart ([bit.cast]/2). kijun takes the letter.
- **Status**: candidate Core issue. CWG list read 2026-12-31 (revision 121c): no issue. Rechecked in S83 (2027-01-01): still revision
  121c (issues up to CWG3270); related, resolved: CWG1578 (NAD, "Value-initialization of aggregates"), CWG2820 (CD7, "Value-initialization
  and default constructors", this draft's /8). Probes: `tests/unclear/dcl-init-list-3-braced-padding.{1,2}.cpp`, and S83's tests named above.

### [dcl.init.general]/5, [basic.types.general]/4: which bits of a union are "its padding bits" that zero-initialization zeroes?

- **Wording**: [dcl.init.general]/5: "if T is a union type, its padding bits are initialized to zero bits and the object's first
  non-static named data member is zero-initialized"; [basic.types.general]/4: "Bits in the object representation of a type or object that
  are not part of the value representation are padding bits", and no paragraph defines the value representation of a union type, whose
  members may differ in size. Readings: (a) a union object's padding bits are those not in its active member's value representation, so
  after zero-initialization the bytes beyond a smaller first member are zero; (b) a union type's value representation is that of its
  largest member (or all of its bytes), so a union has padding bits only beyond every member, and the bytes beyond a smaller first member
  are not zeroed by the union's zero-initialization; (c) the padding bits depend on the member, so "its padding bits" is not defined
  before the first member is.
- **kijun**: (a) (MODEL.md 9.1's S81 [D], bytes of a union beyond its active member are padding; S83's [D]: a value-initialization's
  zero-initialization of a union is marked, `TExpr.padding true`, and zeroes the padding state of all its bytes): byte 0 of a union whose
  first member is of an empty class reads 0 after `u()` (`tests/run/repr-read-padding-meminit-union-value-init.cpp`); the bytes beyond a
  `char` first member are reached only by pointer arithmetic through `unsigned char*` (CWG1701's stop) or by an object created over them,
  which would end the union's lifetime (S76's stop), so kijun stops before the point matters. S87: aggregate initialization
  ([dcl.init.aggr]/6) performs no zero-initialization of the union, so `U u{}` and `A a{}` (`struct A { U u; int k; }`) leave the byte of
  an empty first member with the storage's erroneous value (`tests/run/eb-union-pad-brace-empty-first.cpp`,
  `eb-union-pad-aggregate-empty-first.cpp`; before S87 a stop, S81's `trickPad` making a union's bytes not known), as the letter
  gives; static storage zero (`union-pad-aggregate-static.cpp`), `new A{}` indeterminate (`ub-union-pad-new-aggregate.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`U u = U();` for `union U { char c; int i; }`, bytes 1 to 3 through
  `unsigned char*`) exit 7 at -O0 and -O2, no sanitizer report: zero; probe 2 (`u()` with an empty first member) 7; probe 3 (`U u{};`,
  aggregate initialization, no zero-initialization of the union) 7 too; probe 4 (constant evaluation by `__builtin_bit_cast` of the union)
  rejected, "static assertion expression is not an integral constant expression".
- **GCC** (16.2.0, same flags): probes 1 to 3 exit 7 at -O0 and -O2, no sanitizer report; probe 4 rejected, "'__builtin_bit_cast' is not a
  constant expression because 'U' is a union type".
- Clang and GCC agree with each other and with reading (a) (and zero the bytes for `U u{};` too, which (a) and the letter of
  [dcl.init.aggr] leave erroneous, an erroneous value that may be zero); probe 4 cannot tell the readings apart.
- **Status**: candidate Core issue (small). CWG list read 2027-01-01 (revision 121c, issues up to CWG3270): no issue; related CWG694
  (C++11, "Zero- and value-initialization of union objects", which added the union bullet), CWG2609 (C++26, "Padding in class types").
  Rechecked in S87 (2027-01-01): still revision 121c (issues up to CWG3270), no issue. Probe 5 (S87: `U u{}` and `A a{}` after the stack
  was filled with 0xff): **Clang** 21.1.8 and **GCC** 16.2.0 exit 7 at -O0 and -O2 (both bytes 0), no sanitizer report; they zero the
  union, kijun gives the letter's erroneous byte (an erroneous value may be 0, so no deviation a binary shows). Probes:
  `tests/unclear/union-padding-zero-initialization.{1,2,3,4,5}.cpp`.
- **S88**: under reading (a) a union's copy copies the bits beyond its active member with the rest of its object representation (the
  [class.copy.ctor]/16 entry), so a copy of a union whose byte is padding gives the destination the source's padding state there
  (`tests/run/union-pad-copy-no-active-member-static.cpp`, exit 7 with both compilers). Rechecked 2027-01-01: revision 121c, no change.

### [basic.indet]/1, [conv.lval]/3: what value has a byte, read through `char` or `unsigned char`, whose bits are in different states?

- **Wording**: [basic.indet]/1: "If any bit in the value representation has an indeterminate value, the object has an indeterminate
  value; otherwise, if any bit in the value representation has an erroneous value, the object has an erroneous value": a rule for an
  object's value. A glvalue of type `unsigned char` designating an object of another type reads no `unsigned char` object (S80's entry on
  char access), so the rule does not say what a byte holding a bit-field's value bits and erroneous padding bits reads. Readings: (a) the
  rule applied to the byte as if it were an `unsigned char` object (erroneous here); (b) the byte's value is unspecified.
- **kijun**: (a) (MODEL.md 9.1's S81 [I]; `Repr.bitsState`, `Repr.ofBits` in `formal/Cxx/Sema/Repr.lean`; a bit the machine does not
  know counts after an indeterminate one and before an erroneous one): `tests/run/eb-repr-read-bit-field-automatic.cpp`.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 5 at -O0 and -O2.
- **GCC** (16.2.0, same flags): probe 1 accepted, exit 29 at -O0 (the padding bits from the stack filled with 0xff: 0x1d), 5 at -O2.
- Clang and GCC agree with reading (a)'s erroneous value (anything); no binary can tell (a) from (b).
- **Status**: candidate Core issue (with S80's entry on char access, P1839). CWG list read 2026-12-31 (revision 121c): no issue; related
  CWG3219 (open). Probe: `tests/unclear/basic-indet-1-mixed-byte.1.cpp`.

### [obj.lifetime]/5, [bit.cast]/2, [intro.object]/13: what values do implicitly created objects get from bits that were padding or bit-field bits of the objects there?

- **Wording**: [obj.lifetime]/5 (S80's reading (a) for implicit object creation): "The object representation of a is the contents of the
  storage prior to the call ... The value of each created object o of trivially copyable type U is determined in the same manner as for a
  call to bit_cast<U>(E) ... where E is an lvalue of type U denoting o"; [bit.cast]/2: "A bit in the value representation of the result is
  indeterminate if it does not correspond to a bit in the value representation of from or corresponds to a bit for which the smallest
  enclosing object is not within its lifetime or has an indeterminate value". `from` is `E`, which denotes `o` itself, so the second sentence
  is circular for bits that were padding or a bit-field's bits of the old objects. Readings: (a) the contents of the storage: padding bits
  their padding state (zero for static storage duration, erroneous for automatic), a bit-field's bits its value's; (b) the letter of
  [bit.cast]/2 with `from` the old objects: padding bits correspond to no bit of a value representation, so they are indeterminate and an
  `int` over them undefined when read.
- **kijun**: (a) (MODEL.md 9.4's S81 [I]; `createdCells`, `createdObjCells`, `Repr.regionBytesP` with the root's padding state in
  `viewChoose`, `formal/Cxx/Eval/Machine.lean`): an `int` over a static `S { char a; int b; }`'s `a` (1) and padding is 1
  (`tests/run/operator-new-non-allocating-int-over-padding.cpp`), over an automatic one erroneous
  (`eb-operator-new-non-allocating-int-over-padding-automatic.cpp`); bit-fields created over bytes get their bits
  (`operator-new-non-allocating-bit-fields-over-bytes.cpp`); objects of class types get each scalar subobject's value
  (`operator-new-non-allocating-class-over-int.cpp`); S84: their own padding bits too (MODEL.md 9.4's S84 [I], replacing S81's [D]
  "not known": `createdPads`, `padOfBits`, `familyPadAt`), each padding byte the storage's before the creation: zero over a byte of
  value 0 (`operator-new-non-allocating-class-padding-over-zero-byte.cpp`, `-over-padding.cpp`, `-over-static-bytes.cpp`,
  `-over-value-initialized.cpp`, `-over-new-value-initialized.cpp`, the exact objects of `-exact-member.cpp`, `-exact-element.cpp`, the
  nested creations of `-nested-region.cpp`, `-nested-created.cpp`, `-nested-padding.cpp`), the value of a byte with another value
  (`Repr.Pad.byte`, MODEL.md 9.1's S84 [D]: `-over-nonzero-byte.cpp`, 5; `-over-bit-field.cpp`), erroneous over erroneous bytes
  (`eb-operator-new-non-allocating-class-padding-over-erroneous-bytes.cpp`, `-over-automatic-padding.cpp`,
  `-exact-element-erroneous.cpp`), indeterminate over indeterminate ones (`ub-operator-new-non-allocating-class-padding-over-new-indeterminate.cpp`,
  `-char-indeterminate.cpp`), not known over a pointer's bytes and over the storage of an ended object (`later-` programs of the names
  `-over-pointer`, `-over-ended-object`); padding bits within a byte a bit-field partly holds by bit (the next entry).
- **S83** (the created class's own padding, [obj.lifetime]/5's "the contents of the storage prior to the call"; implemented in S84): an
  `S { char a; int b; }` created over an automatic `alignas(S) unsigned char buf[8] = {1, 0, 0, 0, 2, 0, 0, 0}`, then an `unsigned char`
  over its padding byte 1 (`operator new(1, &q->a + 1)`): Clang 21.1.8 and GCC 16.2.0 exit 7 (the byte 0) at -O0 and -O2, no sanitizer
  report; with `buf[1] = 5` both exit 12 (the byte 5 kept); over a static `Q { char a; int b; }` (padding zero) and over an automatic
  `P { char a; char z; short s; int b; }` with `z` 0, 7 everywhere: probes `tests/unclear/obj-lifetime-5-created-padding.{1,2}.cpp`.
- **S84** (more probes, same commands, 2027-01-01, Clang 21.1.8 and GCC 16.2.0): over a static `Q` exit 7 everywhere (probe 3); over an
  automatic default-initialized `Q` Clang 8, GCC 7 at -O0 and -O2 (probe 4, the stack's bytes, erroneous values); over `new Q` Clang 7 at
  -O0 and 8 at -O2, GCC 7 (probe 5, indeterminate); over `new Q()` 7 (probe 6); over a `T` an earlier call created, 7 (probe 7); no
  sanitizer report in any. Both compilers keep the storage's bytes as the created object's padding, as kijun does now:
  probes `tests/unclear/obj-lifetime-5-created-padding.{3,4,5,6,7}.cpp`.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 1 at -O0 and -O2, the sanitizers reporting nothing; probe 2
  (automatic, the stack filled with 0xff first) exit 1 at -O0 and -O2; probe 3 (`std::bit_cast<T>` of a constexpr `S` in a static_assert)
  rejected, "static assertion expression is not an integral constant expression".
- **GCC** (16.2.0, same flags): probe 1 exit 1 at -O0 and -O2; probe 2 exit 0 at -O0 (the int's bytes 1 to 3 the stack's 0xff), 1 at
  -O2; probe 3 rejected, "non-constant condition for static assertion".
- Clang and GCC agree with each other and with reading (a) at run time; in constant evaluation `std::bit_cast` proper (its `from` the old
  object) follows (b), which kijun's constant mode never reaches (the `void*` conversion, [expr.const.core]/2).
- **Status**: candidate Core issue. CWG list read 2026-12-31 (revision 121c): no issue; related CWG3219 (open), CWG2482 (CD6, "bit_cast and
  indeterminate values"). Rechecked in S84 (2027-01-01): still revision 121c (issues up to CWG3270), no issue. The paragraph this entry's
  heading cites as [bit.cast]/2 is [bit.cast]/3 in the tracked draft (its /2 is now "Constant When"); kept for its name. Probes:
  `tests/unclear/obj-lifetime-5-created-over-padding.{1,2,3}.cpp`. S87 extends reading (a) to a union member an assignment creates
  ([class.union.general]/5, the new entry below).

### [obj.lifetime]/5, [bit.cast]/3: are the padding bits of an object implicit object creation creates the storage's contents, or unspecified?

- **Wording**: [obj.lifetime]/5: "The object representation of a is the contents of the storage prior to the call"; the values of the
  created objects are "determined in the same manner as for a call to bit_cast<U>(E)"; [bit.cast]/3: "Each bit of the value
  representation of the result is equal to the corresponding bit in the object representation of from. Padding bits of the result are
  unspecified." [intro.object]/13 (implicit object creation by the non-allocating forms and the other operations) says nothing of the
  bits. Readings: (a) the object representation, padding bits included, is the storage's contents (the first sentence; bit_cast's rule
  is for values only); (b) the padding bits are unspecified, as a bit_cast result's (the analogy taken as a whole), so a read through
  `unsigned char` of one is unspecified, perhaps indeterminate. Within a byte a bit-field partly holds, (a) gives each padding bit the
  storage's bit there.
- **kijun**: (a) (MODEL.md 9.4's S84 [I]; `createdPads`, `padOfBits` in `formal/Cxx/Eval/Machine.lean`, comment naming [obj.lifetime]/5):
  each padding byte of each created object of a class type takes the state of the storage's bits at its padding positions, by
  [basic.indet]/1's order (indeterminate, not known, erroneous, else their values, `Repr.Pad.byte`): the bits of a byte whose low four
  bits a bit-field `x : 4` holds (`operator-new-non-allocating-class-padding-bits-of-bit-field.cpp`: byte 0 reads 0x5a), the bytes of a
  union no member of which is active (`-union-no-active-member.cpp`), an empty member's byte (`-empty-member.cpp`), a wide bit-field's
  extra bits (`-wide-bit-field-extra-bits.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, -O0 and -O2, `-fsanitize=address,undefined` through asan-run): probe 1 (the
  bit-field's byte) exit 7, probe 2 (the union's bytes) exit 10, probe 3 (the extra bits) exit 16, probe 4 (the byte 5) exit 12,
  everywhere, no sanitizer report.
- **GCC** (16.2.0, same flags): the same results.
- Clang and GCC agree with each other and with (a). Constant evaluation cannot show it: implicit object creation by the non-allocating
  forms does not happen during constant evaluation ([intro.object]/16) and `std::bit_cast` is outside the subset.
- **Status**: candidate Core issue (CWG list read 2027-01-01, revision 121c, issues up to CWG3270: no issue; related CWG2482, CD6, and
  CWG3219, open). Probes: `tests/unclear/obj-lifetime-5-created-padding-bits.{1,2,3,4}.cpp`. S87 extends reading (a) to a union member
  an assignment creates ([class.union.general]/5: the new member's padding bits the storage's bits there before its creation; the next
  entry), with the same functions (`createdPads`, `padOfBits`); rechecked 2027-01-01 (revision 121c, issues up to CWG3270), no issue.

### [class.union.general]/5, [obj.lifetime]/5: what object representation has a union member that an assignment implicitly creates?

- **Wording**: [class.union.general]/5: "an object of the type of X is implicitly created in the nominated storage; no initialization is
  performed and the beginning of its lifetime is sequenced after the value computation of the left and right operands and before the
  assignment", with the note "This ends the lifetime of the previously-active member of the union". Nothing says what the new member's
  bits are: the storage is not obtained ([basic.indet]/1 gives values only to storage obtained), and [obj.lifetime]/5's "The object
  representation of a is the contents of the storage prior to the call" is said of `start_lifetime_as`, not of this creation. For
  `union U { E e; int i; }` (`E` empty), `u.i = 1; u.e = E();` leaves `e`'s byte, padding of `E`, with no rule. Readings: (a) as an
  implicit object creation by the non-allocating forms (S84's reading (a)), the new member's padding bits are the storage's contents before
  its creation: a bit of the old member's value representation its value, a padding bit of it or a bit outside it its padding state; (b)
  they are indeterminate (or unspecified), the new object having no initialization; (c) the ended old member's bytes are dead storage (the
  ended-storage entry), so nothing follows.
- **kijun**: (a) (MODEL.md 9.4's S87 [I]; `memberPads`, `switchPads` in `formal/Cxx/Eval/Machine.lean`, comment naming
  [class.union.general]/5 and [obj.lifetime]/5; C++ `memberPadsOf`): `e`'s byte is `i`'s byte 0, 1 (`tests/run/union-pad-assign-empty-member.cpp`,
  `-designated.cpp`, `-static.cpp`, `-nested.cpp`, `-nested-sequence.cpp`, `-anonymous.cpp`, `-empty-twice.cpp`, `-placed.cpp`), a class
  member created over an int keeps the int's bytes as its padding (`-class-over-int.cpp`), bits by bit where a bit-field shares a byte
  (`-bit-field-old.cpp`, `-bit-field-new.cpp`, `eb-union-pad-assign-bit-field-automatic.cpp`), a padding byte of the old member its
  padding state (`union-pad-assign-empty-over-empty-static.cpp`, `eb-union-pad-assign-empty-over-empty.cpp`), a byte of the union outside
  both members its state (`union-pad-assign-outside-both-members.cpp`); the old member's bytes the new one does not cover stay not known
  (the ended-storage entry, `later-union-pad-old-member-beyond-new.cpp`). The constant mode runs the same creation, so the folded form of
  a constexpr object writes the byte (S85's [I] on [dcl.constexpr]/4).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, -O0 and -O2, `-fsanitize=address,undefined` through asan-run): probe 1 (`u.e` over
  `u.i`) exit 8, probe 2 (`u.p` of `P { char c; E e; short s; }` over `u.i = 0x0201` by `u.p.c = 5`, `p`'s padding byte 1) exit 9, no
  sanitizer report; probe 3 (the creation in a constexpr constructor, the byte read at run time) exit 7 (its constant evaluator gives the
  byte 0); probe 4 (`u.p = P{5, {}, 6}`, the memberwise copy of a temporary after the creation) exit 134 at -O0 (the temporary's stack
  byte), 9 at -O2; probe 5 (`std::bit_cast` of the union in a static_assert) rejected, "static assertion expression is not an integral
  constant expression".
- **GCC** (16.2.0, same flags): probe 1 exit 8, probe 2 exit 9, probe 3 exit 8, probe 4 exit 9 at -O0 and 7 at -O2, no sanitizer report;
  probe 5 rejected, "non-constant condition for static assertion" ("'__builtin_bit_cast' is not a constant expression because 'const U'
  is a union type").
- Clang and GCC agree with each other and with (a) at run time (probes 1, 2; probe 4 is the trivial copy's question, docs/UNCLEAR.md's
  [class.copy.assign]/12 entry); in constant evaluation Clang gives 0 where GCC and kijun keep the old byte (probe 3: catalogue
  `constexpr-union-active-member-switch-padding`, Clang, with probes in `tests/deviations`); probe 5 cannot show the byte.
- **Status**: candidate Core issue. CWG list read 2027-01-01 (revision 121c, issues up to CWG3270): no issue; related CWG2675 (open,
  "start_lifetime_as, placement-new, and active union members"), CWG1404 (open, "Object reallocation in unions"), CWG3219 (open), CWG2482
  (CD6). Probes: `tests/unclear/class-union-general-5-created-member.{1,2,3,4,5}.cpp`.
- **S88**: probe 4's `u.p = P{5, {}, 6}` is the memberwise copy of a class (`P`) into the member the assignment created: the union's copy
  does not apply, so its padding byte keeps the created member's (reading (a) of the [class.copy.assign]/12 entry); a union's own copy
  after the creation copies the created byte (the [class.copy.ctor]/16 entry below: `tests/run/union-pad-copy.cpp`, exit 9 with both
  compilers). Rechecked 2027-01-01: revision 121c, issues up to CWG3270, no change.

### [class.copy.ctor]/16, [class.copy.assign]/13, [basic.indet]/1: is a copied union's object representation the source's, its padding bits and their erroneous and indeterminate values included?

- **Wording**: [class.copy.ctor]/16: "The implicitly-defined copy/move constructor for a union X copies the object representation of X"
  ([class.copy.assign]/13 the same for assignment, "If the source and destination of the assignment are not the same object", the nested
  objects "created"); [basic.types.general]/4: the object representation includes the padding bits; [basic.indet]/1 gives bytes of
  storage obtained indeterminate or erroneous values, which a byte "retains ... until that value is replaced", and [basic.indet]/2 makes
  only the production of such a value by an evaluation undefined or erroneous; nothing says what a copy of an object representation that
  holds such bytes, or the padding states of a union's bytes beyond its active member, gives. Readings: (a) the destination's bits are the
  source's, bit for bit: a value where the source's bit has one (the old member's byte under a created member, S87), an erroneous or
  indeterminate value where the source's has one, so that reading the destination's byte is as reading the source's; (b) only the active
  member's value representation is copied with certainty, the union's other bits (padding of the union) becoming unspecified, as
  [bit.cast]/3 makes padding bits of a result; (c) the copy of an indeterminate byte is itself an evaluation producing an indeterminate
  value, undefined.
- **kijun**: (a) (MODEL.md 9.1's S88 [D]; `unionPads`, `storePads` in `formal/Cxx/Eval/Machine.lean`, comments naming [class.copy.ctor]/16
  and [class.copy.assign]/13; C++ `unionPadsOf`): the class prvalue carries each byte's padding state, which the destination takes
  (`tests/run/union-pad-copy*.cpp`); an automatic union without an active member copied is erroneous
  (`eb-union-pad-copy-no-active-member.cpp`), `new U`'s copied indeterminate (`ub-union-pad-copy-new-no-active-member.cpp`); a source
  whose padding the machine does not know gives a destination not known (`later-union-pad-copy-unknown-source.cpp`); self-assignment
  changes nothing (`union-pad-copy-self-assign.cpp`). The constant mode runs the same copy (the folded form writes the byte).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, -O0 and -O2, `-fsanitize=address,undefined` through asan-run): every run-time form of
  `tests/run/union-pad-copy*.cpp` as kijun gives (exit 8 or 9: the source's byte 1; 7 for a static source without an active member and
  for `new U()`), no sanitizer report; probe 2 (an automatic union without an active member copied) exit 70 at -O0 (the stack's byte 63),
  7 at -O2; probe 1 (`std::bit_cast` of the copy in a `static_assert`) rejected, "static assertion expression is not an integral constant
  expression" (note: "bit_cast from a union type is not allowed in a constant expression"); its constant evaluator gives the byte 0 in
  every copy of `tests/deviations/constexpr-union-copy-padding*.sem.cpp` (exit 7, 7, 7, 7, 6, 7, 7), as its constant values carry no
  padding bits.
- **GCC** (16.2.0, same flags): the same run-time forms as kijun, no sanitizer report; probe 2 exit 7 at -O0 and -O2; probe 1 rejected,
  "non-constant condition for static assertion" ("'__builtin_bit_cast' is not a constant expression because 'const U' is a union type");
  its constant evaluator keeps the source's byte (exit 8 each).
- Clang and GCC agree with each other and with (a) at run time (they copy the bytes); Clang's constant evaluator follows (b) (catalogue
  `constexpr-union-copy-padding`, Clang); no probe can show (c) (a binary's copy of an indeterminate byte is a copy of some byte).
- **Status**: candidate Core issue (small). CWG list read 2027-01-01 (revision 121c, issues up to CWG3270): no issue on the padding bits;
  related CWG2743 (review, "Copying non-trivial objects nested within a union"), CWG2264 (drafting, "Memberwise copying with indeterminate
  value"), CWG2658 (C++23, "Trivial copying of unions in core constant expressions"), CWG2897 (open, "Copying potentially-overlapping
  union subobjects"). Probes: `tests/unclear/class-copy-ctor-16-union-padding.{1,2}.cpp`.

### [expr.static.cast]/12, [intro.object]/1: is a member of a union that is not its active member "an object b" a pointer converted from `void*` can point to?

- **Wording**: [expr.static.cast]/12: "if the original pointer value points to an object a, and there is an object b of type similar to
  T that is pointer-interconvertible with a, the result is a pointer to b. Otherwise, the pointer value is unchanged by the conversion";
  [basic.compound]/5: "one is a union object and the other is a non-static data member of that object"; [intro.object]/1: an object is
  created "when implicitly changing the active member of a union"; [class.union.general]/2: "At most one of the non-static data members
  of an object of union type can be active". Readings: (a) a member that is not active is no object b (one never active does not exist
  as an object; one whose lifetime ended when another became active is not taken either), so the pointer keeps pointing to the union;
  (b) a member once active is an object outside its lifetime and b, so the result points to it and an access through it is undefined
  ([basic.life]/8); for a member never active (a) and (b) agree.
- **kijun**: (a) for every member that is not active (MODEL.md 14's S84 [I]; `activeAlong` in `formal/Cxx/Eval/Machine.lean`, used by
  `fromVoid` and `resolveAt0`, comment naming [expr.static.cast]/12; before S84 the member was found and the read called undefined):
  `tests/run/union-void-pointer-inactive-member.cpp` (exit 3), `implicit-object-union-no-active-repr-read.cpp`,
  `operator-new-non-allocating-class-padding-union-char.cpp`. In constant evaluation the conversion is not constant anyway
  ([expr.const.core]/2: the union's type is not similar to `char`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`u.i` active, `static_cast<char*>(v)`, `*p`) exit 3 at -O0 and -O2, no
  sanitizer report; probes 2 and 3 (the same in a `static_assert`, with `i` and with `c` active) rejected, "static assertion expression
  is not an integral constant expression" (note: "cast from 'void *' is not allowed in a constant expression because the pointed object
  type 'U' is not similar to the target type 'char'").
- **GCC** (16.2.0, same flags): probe 1 exit 3; probe 2 rejected, "non-constant condition for static assertion" ("accessing 'U::c'
  member instead of active 'U::i' member in constant expression": its result points to c, reading (b)); probe 3 accepted (the catalogue's
  `constexpr-void-pointer-interconvertible-member`, S70).
- A binary cannot tell (a) from (b) (the byte read is the same); GCC's constant evaluator follows (b) where the draft makes the
  conversion not constant; Clang and kijun reject it.
- **Status**: candidate Core issue (CWG list read 2027-01-01, revision 121c, issues up to CWG3270: no issue on it; related CWG2287, CD5,
  "Pointer-interconvertibility in non-standard-layout unions", and CWG2675, open, "start_lifetime_as, placement-new, and active union
  members"). Probes: `tests/unclear/expr-static-cast-12-inactive-union-member.{1,2,3}.cpp`.

### [class.copy.assign]/12, [class.copy.ctor]/15, [basic.indet]/1: does a trivial copy of a non-union class replace the destination's padding bits?

- **Wording**: [class.copy.assign]/12: "The implicitly-defined copy/move assignment operator for a non-union class X performs memberwise
  copy-/move assignment of its subobjects" (/15 of [class.copy.ctor] the same for constructors), which leaves the destination's padding
  as it was; [basic.indet]/1: a byte "retains its initial value until that value is replaced". Implementations copy a trivially copyable
  class's bytes. Readings: (a) as written, the padding is the destination's own (zero for one with static storage duration, whatever
  the source's); (b) the copy may copy the padding too (the bytes of the source).
- **kijun**: (a) (MODEL.md 9.1's S81 [D]; `storeVal` in `formal/Cxx/Eval/Machine.lean` leaves the padding state of a non-union class
  stored; a union's copy copies its object representation, [class.copy.ctor]/16, its padding state not known until S88, the source's
  since, the [class.copy.ctor]/16 entry).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`d = a` for a static `d` from an automatic `a`, the stack filled with 0xab,
  then an `int` created over `d.a` and its padding) accepted, exit 0 at -O0 and -O2.
- **GCC** (16.2.0, same flags): probe 1 exit 1 at -O0 (d's padding holds a's stack bytes: the assignment copied them), 0 at -O2.
- Clang and GCC differ at -O0; GCC's result follows (b); kijun gives exit 0 (reading (a)), so no test of tests/run depends on it.
- **Status**: candidate Core issue. CWG list read 2026-12-31 (revision 121c): no issue on padding; related CWG2264 (drafting, "Memberwise
  copying with indeterminate value"). Probe: `tests/unclear/class-copy-assign-12-padding.1.cpp`.
- **S85**: a copy in a constant evaluation, `S s = S(); return s;` initializing an automatic constexpr variable, leaves the variable's
  erroneous padding under (a) (the [class.copy.elision]/1 entry: no elision there); Clang 21.1.8 and GCC 16.2.0 read 0 at -O0 and -O2,
  GCC -O0 the stack's bytes where the variable's initializer is an aggregate local (`tests/unclear/class-copy-elision-1-constexpr-result-padding.2.cpp`).
  Rechecked 2027-01-01: revision 121c, CWG2264 unchanged.
- **S88**: the memberwise copy of a class with a union member: the union's bytes are the source's ([class.copy.ctor]/16,
  [class.copy.assign]/13), the class's own padding bytes outside it keep the destination's state under (a) (before S88 the whole class's
  padding was not known after such a copy): `tests/run/union-pad-copy-class-own-padding.cpp` (static source and destination, exit 8 with
  both compilers, which copy the source's zero), `eb-union-pad-copy-class-own-padding.cpp` (an automatic destination: erroneous by (a);
  Clang 21.1.8 and GCC 16.2.0 copy the source's zero, exit 7 at -O0 and -O2); the same for a class with a bit-field wider than its type,
  whose extra bits' bytes are not known after the copy (S82's [I]) and whose other padding is the destination's
  (`bit-field-wide-copy-own-padding.cpp`, exit 7 with both). Rechecked 2027-01-01: revision 121c, issues up to CWG3270.

### [dcl.constexpr]/4, [basic.indet]/1: are the padding bits of an automatic constexpr object what its initialization leaves in its storage?

- **Wording**: [dcl.constexpr]/4: "An invocation of a constexpr function in a given context produces the same result as an invocation
  of an equivalent non-constexpr function in the same context in all respects except that" it can appear in a constant expression and
  copy elision is not performed; [basic.indet]/1: the bytes of automatic storage have erroneous values, and "If no initialization is
  performed for an object (including subobjects), such a byte retains its initial value until that value is replaced"; what a constant
  expression determines of a class prvalue is its constituent values ([intro.object]/12, [expr.const.const]/4), which padding is not.
  Readings: (a) the object of a constexpr variable with automatic storage duration is initialized as by the same initialization at run
  time, so its padding bits keep the storage's erroneous values where no step of the initialization (a zero-initialization,
  [dcl.init.general]/5) replaced them; (b) the constant evaluation determines the object's value only, and its padding bits are
  unspecified (or what the implementation emits, zero in a constant image).
- **kijun**: (a) (MODEL.md 9.2's S85 [I]; `resultPad`, `foldedPads` in `formal/Cxx/Eval/Const.lean`, `PadStep.fold` in
  `formal/Cxx/Sema/Elab.lean`, comments naming [dcl.constexpr]/4 and [basic.indet]/1): the constant mode's result object begins with the
  padding state of the variable's storage (erroneous for automatic, zero for static storage duration), and the folded form writes the
  states the initialization gave (a value-initialization's zero) and leaves the others: `constexpr W w;` with a user-provided
  constructor reads an erroneous byte (`tests/run/eb-repr-read-padding-folded-user-constructor.cpp`, `-user-constructor-member`,
  `-return-aggregate`, `-aggregate-member-user`, `-base-constructor`, `-union-member-braced`), `constexpr E e = g();` for a `g` returning
  `E()` a zero one (`repr-read-padding-folded-value-init.cpp` and the other `repr-read-padding-folded-*.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probes 1 to 3 accepted; exit 7 at -O0 and -O2 (the byte 0: the object is copied
  from a constant image), no sanitizer report.
- **GCC** (16.2.0, same flags): probes 1 to 3 accepted; probe 1 exit 7 at -O0 and -O2; probe 2 exit 8 at -O0 (the stack's byte: GCC
  stores the members of `S{{}, 2}`, not the padding), 7 at -O2; probe 3 exit 86 at -O0 (2 in another run), 7 at -O2; no sanitizer report.
- A binary cannot tell an erroneous value from another ([basic.indet]/1: each erroneous value is "determined by the implementation");
  GCC at -O0 leaves the stack's bytes in the padding, as reading (a) allows and (b) does too; Clang's zero is allowed by both. The
  compilers' constant evaluators cannot show it either: reading the padding of such an object in a constant expression needs
  `std::bit_cast` (indeterminate padding bits, [bit.cast]/3), outside the subset. kijun's reading (a) makes no binary's result wrong.
- **Status**: candidate Core issue (not checked beyond the CWG list: revision 121c, issues up to CWG3270, 2027-01-01, no issue on
  it; related CWG3219, open). Probes: `tests/unclear/dcl-constexpr-4-folded-padding.{1,2,3}.cpp`.

### [class.copy.elision]/1, [class.copy.ctor]/15, [basic.indet]/1: what padding has the result object of a constexpr call whose return statement copies a local?

- **Wording**: [class.copy.elision]/1: "Copy elision is not permitted where an expression is evaluated in a context requiring a constant
  expression ([expr.const.const]) and in constant initialization ([basic.start.static])", with [dcl.constexpr]/4's second bullet; a
  constexpr variable "shall be constant-initializable" ([dcl.constexpr]/6). [class.copy.ctor]/15: the implicitly-defined copy
  constructor "performs a memberwise copy of its bases and members", which leaves the destination's padding (S81's [I],
  docs/UNCLEAR.md's [class.copy.assign]/12 entry). Readings: (a) the initializer of an automatic constexpr variable is such a context
  (its full-expression must be a constant expression), so `S s = S(); return s;` copies the local into the result object, the
  variable, whose padding keeps its erroneous values; (b) it is not (the variable has no constant initialization, which is for static
  storage duration), elision is permitted, and the padding is the local's zero or the variable's erroneous one, unspecified.
- **kijun**: (a) (MODEL.md 9.2's S85 [I]; the constant mode performs no copy elision, `Eval.constEvalObj`; S81's [I] on the memberwise
  copy): `tests/run/eb-repr-read-padding-folded-return-local-copy.cpp` is erroneous.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 exit 7 at -O0 and -O2; probe 2 (the same call initializing an automatic
  variable that is not constexpr and a constexpr one) exit 3 at -O0 and -O2 (both bytes 0); no sanitizer report.
- **GCC** (16.2.0, same flags): probe 1 exit 7 at -O0 and -O2; probe 2 exit 0 at -O0 (both bytes the stack's: no zero reaches either
  object's padding), 3 at -O2; no sanitizer report.
- As in the [dcl.constexpr]/4 entry, the binaries cannot tell an erroneous value from zero; GCC -O0's stack bytes in the constexpr
  object show no zero-initialized padding reached it, as under (a). kijun takes (a).
- **Status**: candidate Core issue (CWG list 2027-01-01, revision 121c, up to CWG3270: no issue). Probes:
  `tests/unclear/class-copy-elision-1-constexpr-result-padding.{1,2}.cpp`.

### [class.bit]/1, [basic.fundamental]/10: what is the width of `bool`, so whether `bool b : 9` (or `bool b : 4`) has padding bits?

- **Wording**: [class.bit]/1: "If the width of a bit-field is larger than the width of the bit-field's type (or, in case of an
  enumeration type, of its underlying type), the extra bits are padding bits"; width is defined for the signed and unsigned integer
  types ([basic.fundamental]/1, /2) and, through their underlying types, for the character types (/7's note: "A bit-field of narrow
  character type whose width is larger than the width of that type has padding bits"); [basic.fundamental]/10 gives `bool` "the same
  object representation, value representation, and alignment requirements as an implementation-defined unsigned integer type" but no
  width, and its values are only `true` and `false`. Readings: (a) `bool`'s width is that of the unsigned integer type whose value
  representation it has (8 on the targets), so `bool b : 9` has one padding bit and `bool b : 4` none; (b) its width is 1 (the bits
  its two values need), so `bool b : 4` has three padding bits; (c) `bool` has no width, and /1 does not apply to it.
- **kijun**: (a) (MODEL.md 14's S82 [I]; `Basic.bits`, `Layouts.fieldTypeBits` in `formal/Cxx/Sema/Types.lean`, comment naming
  [class.bit]/1): `bool b : 9` has 8 value bits (`tests/run/bit-field-wide-layout.cpp`, `bit-field-wide-values.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted with no diagnostic for either; sizeof 2 and 3, alignment 1; after
  `x.b = true` for `bool b : 9` the bytes are 1 and 0; exit 0 at -O0 and -O2.
- **GCC** (16.2.0, same flags): probe 1 accepted, "warning: width of 'B::b' exceeds its type" for `bool b : 9` only (none for `bool b :
  4`, so GCC counts 8 bits, reading (a)); the same sizes and bytes.
- Clang and GCC agree with each other and lay both out as reading (a) does (the Itanium ABI's case split is by `sizeof(bool)*8`);
  no binary tells (a) from (b) for `bool b : 4`, whose three upper bits both compilers write as zero.
- **Status**: candidate Core issue. CWG list read 2027-01-01 (revision 121c, issues up to CWG3270): no issue on `bool`'s width;
  related CWG1861 (CD4, oversized bit-fields of narrow character types: the note of /7), CWG1943 (CD5, the meaning of "bit", resolved
  by P1236R1), CWG2519 (CD7, the object representation of a bit-field). Probe: `tests/unclear/class-bit-1-bool-width.1.cpp`.

### [class.bit]/1, [basic.types.general]/2: what values do the extra bits of a bit-field wider than its type have after a store to it?

- **Wording**: [class.bit]/1: "the extra bits are padding bits"; [basic.types.general]/2: "The object representation of a bit-field
  object is the sequence of N bits taken up by the object, where N is the width", the padding bits those that are not part of the value
  representation; [basic.fundamental]/4 (for integer types): "Each set of values for any padding bits ... are alternative
  representations of the value". Nothing says what a store to the bit-field ([expr.assign]/2, an initialization) does to them. Readings:
  (a) a store replaces the value, whose representation is the value bits, so the padding bits keep what they held (the storage's initial
  state, zero after a zero-initialization); (b) a store gives the object a value, which any set of padding bits represents, so after it
  the padding bits are unspecified.
- **kijun**: (b) where it matters, as a stop: before any store the extra bits have the padding state of the storage (zero for static
  storage duration and after a zero-initialization, erroneous for automatic, indeterminate for dynamic storage duration; MODEL.md 9.1's
  S81 [D]); after a store, or a copy of a class with such a bit-field, the machine does not know them and a read of a byte holding them
  stops (MODEL.md 9.1's S82 [I]; `storeVal` and `byteAt` in `formal/Cxx/Eval/Machine.lean`, comment naming [class.bit]/1):
  `tests/run/bit-field-wide-repr-extra-bits.cpp` (zero, no store), `eb-bit-field-wide-repr-extra-bits-automatic.cpp`,
  `ub-bit-field-wide-repr-extra-bits-new.cpp`, `later-bit-field-wide-repr-extra-bits-after-store.cpp`. S84: the stop for an object
  implicit object creation created over them names the case ("... created over the extra bits of a bit-field wider than its type after
  a store to it, which the draft gives no value (Clang writes zero bits, GCC keeps them) ..."; the padding state `Repr.Pad.wideStore`
  that `storeVal` writes, `Alloc.reprWide`, `reprStopMsg`), also after a copy of a class with one
  (`later-bit-field-wide-repr-extra-bits-after-copy.cpp`); the extra bits of an object implicit object creation created, before any
  store, are the storage's contents (the [obj.lifetime]/5 entries: `operator-new-non-allocating-class-padding-wide-bit-field-extra-bits.cpp`).
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`, warnings only: "width of bit-field 'x' (40 bits) exceeds the width of its type; value
  will be truncated to 32 bits"): probe 1 (the object filled with 0xff by `memset`, then a store) exit 0 at -O0 and -O2, printing `0 240 0`:
  `s.x = 5` for `int x : 40` writes zero into the extra byte, `c.c = 5` for `unsigned char c : 12` zeroes the four extra bits (240: the
  byte's upper four bits, not the bit-field's, kept), a copy assignment from a `S t{3, ...}` writes zero.
- **GCC** (16.2.0, same flags; "warning: width of 'S::x' exceeds its type"): probe 1 prints `255 255 0` at -O0 and `255 255 85` at -O2:
  the stores leave the extra bits as they were; the copy copies the source's (zero at -O0, at -O2 stack bits, 85, where `t`'s extra
  byte was never written).
- Clang writes zero bits (reading (b)'s freedom used), GCC follows (a); they differ, so kijun takes neither value and stops. Both write
  zero at the initialization of an automatic `S s{-1}` on a dirtied stack (probed with `bytes.cpp` of this session, not kept).
- **Status**: candidate Core issue. CWG list read 2027-01-01 (revision 121c, issues up to CWG3270): no issue on it; related CWG2519 (CD7,
  the object representation of a bit-field, which made the extra bits part of it), CWG1943 (CD5), CWG3219 (open). Rechecked in S83
  (2027-01-01): still revision 121c (issues up to CWG3270), no issue; kijun's stop unchanged, its message still S76's generic one for the
  object created over the bytes (the narrower message is in CLAUDE.md's Next). Rechecked in S84 (2027-01-01): still revision 121c
  (issues up to CWG3270), no issue; the stop kept, with its own message now. Probe: `tests/unclear/class-bit-1-extra-bits-after-store.1.cpp`.
- **S88**: a copy of a class with a bit-field wider than its type still makes the extra bits' bytes `wideStore` (the message unchanged), and now leaves the class's other padding bytes the destination's (`tests/run/bit-field-wide-copy-own-padding.cpp`; before, the whole class's padding was not known); a wide bit-field within a union's active member is copied with the union's bytes, the source's `wideStore` with them. Rechecked 2027-01-01 (S88): CWG list revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, probes not rerun.

### [conv.prom]/5: are "the values of the bit-field" of a bit-field wider than its type those of its type?

- **Wording**: [conv.prom]/5: "A converted bit-field of integral type can be converted to a prvalue of type int if int can represent
  all the values of the bit-field; otherwise, it can be converted to unsigned int if unsigned int can represent all the values of the
  bit-field"; [class.bit]/4 speaks of "a hypothetical signed or unsigned integer type with width N" for the values a bit-field of width
  N preserves. Readings: (a) the values of a bit-field wider than its type are its type's (its extra bits are padding bits, /1), so
  `unsigned short us : 20` promotes to `int` and `unsigned u : 40` to `unsigned int`; (b) its values are those of the hypothetical type
  of width N, so `unsigned short us : 20` (values up to 2^20 - 1) still promotes to `int`, but `unsigned u : 40` would promote to neither
  and stay `unsigned int` by /2 (the same result on the targets) while `int x : 40`'s values would exceed `int`'s.
- **kijun**: (a) (MODEL.md 14's S82 [I]; `bitPromote` in `formal/Cxx/Sema/Elab.lean`, counting the smaller of the width and the type's;
  on the targets (b) gives the same promoted types for every bit-field of the subset, see below): `tests/run/bit-field-wide-values.cpp`.
- **Clang** (21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (overload resolution on `f(int)`, `f(unsigned)`, `f(long)` of `+s.x`,
  `+s.u`, `+s.us`, `+s.uc`, `+s.l`, in a static_assert and at run time) accepted, exit 0 at -O0 and -O2: `int`, `unsigned`, `int`,
  `int`, `long`.
- **GCC** (16.2.0, same flags): the same, exit 0 at -O0 and -O2.
- Clang and GCC agree with each other and with (a); (b) would give the same types here except that it leaves `int x : 40` without a
  promotion (its type `int` is kept by /2 anyway), so no probe tells them apart on these targets.
- **Status**: candidate Core issue (small). CWG list read 2027-01-01 (revision 121c): no issue; related CWG2485 (CD7, "Bit-fields in
  integral promotions"), CWG2950 (open, value preservation in enumeration vs. integer bit-fields). Probe:
  `tests/unclear/conv-prom-5-wide-bit-field.1.cpp`.

### [dcl.fct.def.default]/3, [class.dtor]/9, [class.default.ctor]/4, [class.copy.ctor]/13: is a special member function explicitly defaulted after its first declaration constexpr?

- **Wording**: [dcl.fct.def.default]/3: "A function explicitly defaulted on its first declaration is implicitly inline, and is
  implicitly constexpr if it is constexpr-suitable. [Note: Other defaulted functions are not implicitly constexpr.]" (the note
  is CWG2570's). /5: "A user-provided explicitly-defaulted function (i.e., explicitly defaulted after its first declaration) is
  implicitly defined at the point where it is explicitly defaulted". Against that, [class.dtor]/9: "A defaulted destructor is a
  constexpr destructor."; [class.default.ctor]/4: "The implicitly-defined default constructor is constexpr."; [class.copy.ctor]/13:
  "The implicitly-defined constructor is constexpr."; and [class.copy.assign]'s counterpart; each says so of every defaulted (or
  implicitly-defined) function, those defaulted after their first declaration included. Readings: (a) /3 and its note: such a
  function is constexpr only if declared `constexpr`, and then every declaration says so ([dcl.constexpr]/1); (b) the special
  members' paragraphs: it is constexpr whatever its declarations say, so `struct S { ~S(); }; S::~S() = default;` has a literal
  type and `S::S() = default;` can be called in constant expressions.
- **kijun**: (a), by CWG2570's intent (MODEL.md 9.2's S86 [I]): `CtorInfo.constexpr`, `AssignInfo.constexpr` and
  `ClassInfo.dtorConstexpr` are the declaration's in the class, the explicitly-defaulted definition only checked against it
  (`elabMethod`, [dcl.constexpr]/1); so `Env.callWhy` calls such a function not constexpr, `Env.literal` does not count such a
  destructor, and `Consts.userDtors` holds the class (`tests/run/ill-out-default-not-constexpr-*.cpp`). Declared `constexpr` on
  both declarations, they are constexpr (`tests/run/out-default-constexpr-*.cpp`).
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (a default constructor in a static_assert) rejected,
  `error: static assertion expression is not an integral constant expression` (note: "non-constexpr constructor 'S' cannot be
  used in a constant expression"); probe 2 (a destructor in a constant evaluation) rejected, the same error (note:
  "non-constexpr function '~S' cannot be used in a constant expression"); probe 3 (a constexpr variable) rejected, `error:
  constexpr variable cannot have non-literal type 'const S'` (note: "'S' is not literal because its destructor is not
  constexpr"); probe 4 (a copy constructor) rejected, `error: constexpr variable 'b' must be initialized by a constant
  expression`; probe 5 (a copy assignment operator) rejected, `error: static assertion expression is not an integral constant
  expression`.
- **GCC** (g++ (GCC) 16.2.0, same flags): probes 1, 2 and 5 rejected, `error: non-constant condition for static assertion`
  (probe 2: "call to non-'constexpr' function 'S::~S()'"); probe 3 rejected, `error: the type 'const S' of 'constexpr' variable
  'g' is not literal`; probe 4 rejected, `error: call to non-'constexpr' function 'S::S(const S&)'`.
- Clang and GCC agree with each other and with kijun's reading (a).
- **Status**: CWG2570 (CD7) added /3's note with intent (a), but left [class.dtor]/9, [class.default.ctor]/4, [class.copy.ctor]/13
  and [class.copy.assign] saying (b): candidate Core issue (the CWG list, revision 121c with issues up to CWG3270, has none on it;
  checked 2027-01-01). Probes: `tests/unclear/dcl-fct-def-default-3-out-of-class-constexpr.{1,...,5}.cpp`.

### [basic.def.odr]/9, [class.dtor]/14, [class.temporary]/1: is the destructor of a temporary of an unevaluated operand potentially invoked?

- **Wording**: [basic.def.odr]/9: "A destructor for a class is odr-used if it is potentially invoked"; [class.dtor]/14: "A
  destructor is potentially invoked if it is invoked or as specified in [expr.new], [stmt.return], [dcl.init.aggr],
  [class.base.init], and [except.throw]"; [class.temporary]/1: "Even when the creation of the temporary object is unevaluated
  ..., all the semantic restrictions shall be respected as if the temporary object had been created and later destroyed." In
  `sizeof(S{}.v)` and `typeid(S{})` (a class that is not polymorphic, [expr.typeid]/5) no temporary is created, so nothing
  invokes `~S`. Readings: (a) not potentially invoked, so not odr-used, as a function named in an unevaluated operand is not
  (/8's "potentially evaluated"); (b) the "as if" of [class.temporary]/1 makes it potentially invoked, so it needs a definition.
  [class.dtor]/14's list names no unevaluated case, and its "invoked" is not defined for an evaluation that does not happen.
- **kijun**: (a) (MODEL.md 14's S89 [I]): the typed tree keeps nothing of an unevaluated operand, so `finish`'s closure
  (`TExpr.odrFns`) does not see the destructor; access and deletion are still checked there (`dtorCheck`, S34's
  `unevaluated-prvalue-destructor`). `tests/run/odr-dtor-declared-sizeof.cpp`, `-sizeof-member.cpp`, `-typeid.cpp` run.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`, -O0 and -O2): probes 1 to 3 link and exit 0.
- **GCC** (g++ (GCC) 16.2.0, same flags): probes 1 to 3 link and exit 0.
- Clang and GCC agree with each other and with kijun; a link shows only that no reference is emitted (no diagnostic is required,
  /12). Probes: `tests/unclear/basic-def-odr-9-unevaluated-temporary.{1,2,3}.cpp`.
- **Status**: not checked against the CWG list beyond its table of contents (no issue names it, revision 121c); a note in
  [class.dtor]/14 or [class.temporary]/1 would settle it. Rechecked 2027-01-02 (S90): the CWG list is still revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, so the probes were not rerun. Rechecked 2027-01-02 (S91): still revision 121c, issues up to CWG3270, no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun.
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.

### [class.dtor]/12, [basic.def.odr]/8: is a pure virtual destructor odr-used by the implicit destructor of a derived class no object of which is created?

- **Wording**: [basic.def.odr]/8: "A virtual member function is odr-used if it is not pure." The implicitly declared
  destructor of `D : B` with `virtual ~B() = 0;` is virtual and not pure, so it is odr-used and implicitly defined
  ([class.dtor]/11), and its definition calls `B`'s destructor ([class.dtor]/13), which is then potentially invoked, odr-used
  (/9) and needs a definition (/12). [class.dtor]/12: "If the destructor of a class is virtual and any objects of that class or
  any derived class are created in the program, the destructor shall be defined", which suggests a virtual destructor needs a
  definition only if objects are created. Readings: (a) the letter of /8 and /9, a definition needed whenever a derived class
  exists; (b) /12's condition, none while no object of the class or a derived class is created.
- **kijun**: (a) (MODEL.md 14's S89 [I]): `ill-odr-dtor-pure-virtual-unused-derived.cpp` and `ill-odr-dtor-implicit-virtual-unused.cpp`
  (the same through a member's destructor) are ill-formed, no diagnostic required; the reference diagnoses them.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`, -O0 and -O2): probes 1 and 2 link and exit 0 (the virtual table of
  `D`, and so its destructor, is emitted only where used).
- **GCC** (g++ (GCC) 16.2.0, same flags): probes 1 and 2 link and exit 0.
- Clang and GCC agree with each other; whether they follow (b) or merely emit nothing is not observable (no diagnostic is
  required). Probes: `tests/unclear/class-dtor-12-pure-virtual-unused-derived.{1,2}.cpp`.
- **Status**: candidate Core issue (not in the CWG list's table of contents, revision 121c). Rechecked 2027-01-02 (S90): the CWG list is still revision 121c, issues up to CWG3270, no change; Clang 21.1.8 and GCC 16.2.0 unchanged, so the probes were not rerun. Rechecked 2027-01-02 (S91): still revision 121c, issues up to CWG3270, no change; compilers unchanged (21.1.8, 16.2.0), probes not rerun.
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.

### [dcl.init.ref]/5.3, /5.4, [class.bit]/3: does a reference to const or an rvalue reference bind a bit-field of a reference-compatible type to a temporary?

- **Wording**: [dcl.init.ref]/5.3 binds directly "an rvalue (but not a bit-field)" that is reference-compatible; otherwise
  /5.4: "T1 shall not be reference-related to T2", and only then the initializer is "implicitly converted to a prvalue of type
  T1" for a temporary. [class.bit]/3's note: "If the initializer for a reference of type `const T&` is an lvalue that refers to
  a bit-field, the reference is bound to a temporary initialized to hold the value of the bit-field". For `struct S { int b : 3;
  };`, `const int& r = s.b;`, `const int& c = static_cast<S&&>(s).b;`, `int&& x = static_cast<S&&>(s).b;` and `int&& y = S{3}.b;`
  the referenced type `int` is reference-related to the bit-field's `int`, so by the letter of /5.4 all four are ill-formed
  (since CWG2801), against the note. Readings: (a) the letter, ill-formed; (b) the note's temporary, for a reference to const
  and for an rvalue reference to an rvalue bit-field (CWG3139's suggested resolution: if T1 is reference-related, only
  reference-compatibility and, for an rvalue reference, a non-lvalue initializer are required).
- **kijun**: (b) (MODEL.md 14's S90 [I]; `rvalueRefBlocked` in Elab.lean, C++ `Sema::rvalueRefBlocked`): an rvalue bit-field
  binds either kind to a temporary holding its value, as a reference to const bound to an lvalue bit-field did before S90
  (MODEL.md 14's bit-field [D]); an lvalue bit-field does not bind an rvalue reference (/5.4 and the suggested resolution
  agree). `tests/run/rvalue-ref-bit-field.cpp`, `ill-rvalue-ref-bit-field-lvalue.cpp`.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`, -O0 and -O2): probes 1 to 4 accepted (exit 2, 2, 6, 2);
  probe 5 rejected ("rvalue reference to type 'int' cannot bind to lvalue of type 'int'").
- **GCC** (g++ (GCC) 16.2.0, same flags): probes 1 to 4 accepted (exit 2, 2, 6, 2); probe 5 rejected ("cannot bind rvalue
  reference of type 'int&&' to lvalue of type 'signed char:3'").
- Clang and GCC agree with each other and with kijun's reading. (Separately, Clang 21 binds `static_cast<int&&>(s.b)` to the
  bit-field itself, against [expr.static.cast]/3's explicit lvalue-to-rvalue conversion: catalogue
  `static-cast-rvalue-reference-bit-field`.) Probes: `tests/unclear/dcl-init-ref-5-bit-field-temporary.{1,...,5}.cpp`.
- **Status**: CWG3139 (open, "Temporaries for bit-fields in reference initialization", read 2027-01-02, revision 121c); CWG1295
  (CD3) introduced /5.3's bit-field exclusion. Rechecked 2027-01-02 (S91): CWG3139 still open, revision 121c, issues up to CWG3270; compilers unchanged, probes not rerun.
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.

### [class.copy.ctor]/10, [class.copy.assign]/7, [class.union.anon]/1, [class.mem.general]/4: are the defaulted copy and move constructors and assignment operators of a class with an anonymous union member decided by the anonymous union's constructors, or by its members?

- **Wording**: [class.copy.ctor]/6 and /8 declare no copy or move constructor for an anonymous union ("and the class is not an
  anonymous union", "X is not an anonymous union"), and [class.copy.assign]/2, /4 no assignment operator. /10 deletes a
  defaulted copy/move constructor of X if X has "a potentially constructed subobject of type M ... for which overload resolution
  ..., as applied to find M's corresponding constructor, either does not result in a usable candidate or, in the case of a
  variant member, selects a non-trivial function"; [class.copy.assign]/7 the same for "a direct non-static data member of
  class type M". The anonymous union member is a non-static data member of X ([class.union.anon]/1), and its members are
  direct members of X too ([class.mem.general]/4: "including anonymous union members and direct members thereof") and variant
  members of X ([class.union.general]/2). Readings: (a) the letter for the anonymous union member: its type M has no
  constructor or assignment operator, so overload resolution finds no usable candidate and every class with an anonymous union
  member has deleted copy and move constructors and assignment operators; (b) the anonymous union member is copied and moved
  as its members are, each a variant member of X, so a member whose selected move constructor (move assignment operator) is not
  trivial deletes X's defaulted move constructor (move assignment operator) and is then ignored ([over.match.funcs.general]/9),
  the copy constructor copying.
- **kijun**: (b) (MODEL.md 14's S91 [D] on anonymous unions; `moveOk` and `memberAssign` in Elab.lean's `elabClass`, C++ the
  same): the subset gives an anonymous union the implicit declarations of any union (which nothing but its enclosing class's
  memberwise functions can call), and the enclosing class's defaulted move constructor and move assignment operator are deleted
  exactly where the anonymous union's own are (its variant members' rules), not made usable by the fallback to the union's copy
  constructor; the copy constructor and copy assignment operator were already decided by the union's, as before S91.
  `tests/run/implicit-move-anonymous-union.cpp`, `ill-implicit-move-anonymous-union-rvalue-member.cpp`,
  `ill-implicit-move-assign-anonymous-union.cpp`.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`, -O0 and -O2): probe 1 accepted, exit 0; probe 2 accepted, exit
  0, `M(M&&)` not called; probe 3 rejected ("call to implicitly-deleted copy constructor of 'S'"); probe 4 rejected ("object of
  type 'S' cannot be assigned because its copy assignment operator is implicitly deleted").
- **GCC** (g++ (GCC) 16.2.0, same flags): probes 1 and 2 accepted, exit 0, nothing printed; probe 3 rejected ("use of deleted
  function 'S::S(S&&)'"); probe 4 rejected ("use of deleted function 'S& S::operator=(S&&)'").
- Clang and GCC agree with each other and with kijun's reading (b). Probes:
  `tests/unclear/class-copy-ctor-10-anonymous-union.{1,...,4}.cpp`.
- **Status**: candidate Core issue (the CWG list, revision 121c, issues up to CWG3270, read 2027-01-02, has none on it; CWG2743,
  review, is about copying non-trivial objects nested within a union, CWG2773, open, about naming anonymous union members).
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.

### [over.over]/1, [over.best.ics.general]/1, [over.match.viable]/4: what implicit conversion sequence does an argument designating an overload set have?

- **Wording**: [over.over]/1 resolves "an expression that designates an overload set S and that appears without arguments" by
  "the target type required in the context", one target being "a parameter of a function ([expr.call])"; [over.match.viable]/4
  needs "an implicit conversion sequence ... that converts that argument to the corresponding parameter", and
  [over.best.ics.general] forms sequences from an expression's type, which an overload set does not have. Only the note of
  [over.over] ("If f and g are both overload sets, the Cartesian product of possibilities is considered to resolve f(&g)")
  says overload resolution and [over.over] combine. Readings: (a) for each candidate, the parameter type is the target: the
  function it selects is the argument, an identity (Exact Match, the function-to-pointer conversion being an Lvalue
  Transformation), and a candidate whose parameter selects no function is not viable; (b) the set is resolved once, with no
  target, before overload resolution (then `use(f)` with two functions named `f` is always ill-formed, [over.over]/5).
- **kijun**: (a) (`ovlSelect` in Elab.lean, C++ `Sema::ovlSelect`, at the start of `icsValueWith` and `icsRefWith`; the
  selected candidate's argument resolved again with its checks, `Env.resolveOvl`). `tests/run/func-ptr-overload-set.cpp`.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (both candidates select a function) rejected, "call
  to 'use' is ambiguous"; probe 2 (one does) accepted, exit 10.
- **GCC** (g++ (GCC) 16.2.0, same flags): probe 1 rejected, "call of overloaded 'use(<unresolved overloaded function type>)' is
  ambiguous"; probe 2 accepted, exit 10.
- Clang and GCC agree with each other and with kijun's reading (a). Probes:
  `tests/unclear/over-over-1-argument-overload-set.{1,2}.cpp`.
- **Status**: not a defect by the note's intent; candidate Core issue for the normative wording (the CWG list, revision 121c,
  issues up to CWG3270, read 2027-01-02: CWG2572, review, "Address of overloaded function with no target", concerns the
  no-target case; none this one).
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.

### [over.match.call.general]/2, [dcl.fct.default]/1, [over.match.viable]/2: does a call of the address of an overload set use default arguments?

- **Wording**: "If the postfix-expression is the address of an overload set, overload resolution is applied using that set as
  described above", and [over.match.viable]/2 makes a candidate with more parameters than arguments viable if the rest have
  default arguments. But the call is through a prvalue pointer to function ([expr.call]/1), whose function type has no default
  arguments ([dcl.fct.default]/3's footnote: they "cannot appear ... in declarations of pointers to functions"). Readings: (a)
  overload resolution, then the call of the selected function with its default arguments, as a call by name; (b) overload
  resolution selects the function, the call is through its address, as many arguments as its parameters.
- **kijun**: not decided: a call of the address of one function with as many arguments as parameters is the call through the
  pointer (both readings agree); with fewer arguments, and the address of an overload set of two or more functions, the call
  stops, naming the case (`callThrough`'s `addrSet` in Elab.lean, C++ the same). `tests/run/later-func-ptr-address-overload-call.cpp`
  (probe 1 cannot be a `later-` program: GCC rejects it).
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`(&g)()` with `g(int x = 4)`) accepted, exit 4 (the
  default argument used, reading (a)); probe 2 (`(&f)(0L)` of `f(int)`, `f(long)`) accepted, exit 2.
- **GCC** (g++ (GCC) 16.2.0, same flags): probe 1 rejected, "too few arguments to function" (reading (b)); probe 2 accepted,
  exit 2.
- Clang and GCC disagree on probe 1. Probes: `tests/unclear/over-match-call-general-2-default-argument.{1,2}.cpp`.
- **Status**: candidate Core issue (none on the CWG list, revision 121c, issues up to CWG3270, read 2027-01-02).
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.

### [dcl.link]/5, [dcl.name]/1: do the function declarators in the body of a function defined in a linkage-specification, and the abstract declarators of its type-ids, get its language linkage?

- **Wording**: "In a linkage-specification, the specified language linkage applies to the function types of all function
  declarators and to all functions and variables whose names have external linkage"; a function body is part of the
  function-definition, which is the declaration in the linkage-specification; a type-id's type is "the same as the type of the
  hypothetical identifier" of a declarator ([dcl.name]/1). Readings: (a) textually: every function declarator (and abstract
  declarator) the tokens of the linkage-specification contain, those in function bodies included; (b) only the declarators of
  the declarations it directly contains, their parameters' included (the example's `pf`).
- **kijun**: (a) (`State.cLink` in Lookup.lean, set by the parser's `topLevel` for every token of a linkage-specification;
  MODEL.md 4's S92 [D]).
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probe 1 accepted, exit 0; no probe can tell the readings
  apart, since Clang gives function types no language linkage (catalogue `function-type-language-linkage`).
- **GCC** (g++ (GCC) 16.2.0, same flags): probe 1 accepted, exit 0; likewise.
- Neither compiler distinguishes the readings; kijun's (a) makes probe 1 ill-formed by [dcl.link]/1. Probe:
  `tests/unclear/dcl-link-5-function-body-declarators.1.cpp`.
- **Status**: candidate Core issue (the CWG list, revision 121c, read 2027-01-02: CWG1555, NAD, "Language linkage and function
  type compatibility", confirms that the linkage is part of the type; CWG1185 and CWG678 are about member functions).
  Rechecked in S93 (2027-01-02): revision 121c, issues up to CWG3270, no change; compilers unchanged (clang 21.1.8, GCC 16.2.0), probes not rerun.

### [dcl.fct]/19, [dcl.init.general]/1: which rule makes ill-formed a function declared through a typedef-name of function type with an initializer?

- **Wording**: "A typedef of function type may be used to declare a function but shall not be used to define a function"
  ([dcl.fct]/19, its example `F fv { } // error`); the grammar's init-declarator is "declarator initializer" for any declarator,
  and [dcl.init.general]/1 says only that the process of initialization "applies to all initializations". No sentence found says
  that the declaration of a function has no initializer: `F f = g;` and `F f(g);` (with `typedef int F(int);`) declare a function
  `f` with an initializer, which initializes nothing. Readings: (a) ill-formed by [dcl.fct]/19 read broadly (`F fv { }`'s
  braces taken for an initializer rather than a function-body); (b) ill-formed because only an object or reference can be
  initialized ([dcl.init.general] speaks of objects and references throughout), a rule the draft leaves implicit; (c) the draft
  is silent.
- **kijun**: not decided: such a declaration stops ("an initializer in the declaration of a function through a typedef-name of
  function type is not in the reference yet", `Parse.fnTypedefInit`, C++ `kFnTypedefInit`; MODEL.md 14's S93 [D]); `F f { }` is
  [dcl.fct]/19's error.
- **Clang** (clang version 21.1.8, `-std=c++2c -pedantic-errors`): probe 1 (`F f = g;` at namespace scope) rejected, "illegal
  initializer (only variables can be initialized)"; probe 2 (`F f(g);` in a block) rejected the same way.
- **GCC** (g++ (GCC) 16.2.0, same flags): probe 1 rejected, "function 'int f(int)' is initialized like a variable"; probe 2 the
  same.
- Clang and GCC agree the programs are ill-formed (reading (b)'s rule); kijun stops. Probes:
  `tests/unclear/dcl-fct-19-typedef-initializer.{1,2}.cpp`.
- **Status**: candidate Core issue (none on the CWG list, revision 121c, issues up to CWG3270, read 2027-01-02).

