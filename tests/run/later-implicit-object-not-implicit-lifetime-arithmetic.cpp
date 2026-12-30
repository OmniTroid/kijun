// expect: not in the reference yet
// [intro.object]/13, [expr.add]/4, [basic.life]/7 (S68): pointer arithmetic on a pointer to a class that is not an implicit-lifetime
// class into storage operator new returned, then a placement new-expression there: defined under the choice of an array of the
// class (an implicit-lifetime type whose elements' lifetimes do not begin), which the machine does not represent
#include <new>
struct S { int v; ~S() {} };
int main() { S* s = static_cast<S*>(operator new(2 * sizeof(S))); S* s1 = s + 1; new (s1) S{2}; int r = s1->v; s1->~S(); operator delete(s); return r - 2; }
