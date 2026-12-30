// expect: exit 0
// [intro.object]/2, /13, /14, [basic.life]/9, /10 (S68, docs/UNCLEAR.md): a pointer converted from operator new's result to S*,
// S not an implicit-lifetime class (a user-provided destructor), before the placement new-expression of an S: defined under the
// choice of an implicitly created aggregate whose first member is an S (W { S s; }, an implicit-lifetime class), which the
// pointer points to and which the new S becomes; the machine runs it as the pointer to the storage's start
#include <new>
struct S { int v; ~S() {} };
int main() { void* p = operator new(sizeof(S)); S* r = static_cast<S*>(p); new (p) S{4}; int x = r->v; r->~S(); operator delete(p); return x - 4; }
