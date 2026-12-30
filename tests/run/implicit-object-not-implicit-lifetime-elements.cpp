// expect: exit 7
// [intro.object]/2, /13, [basic.types.general]/8 (S71): arithmetic on an S* (S not an implicit-lifetime class) chooses the maximal
// array of S, no element within its lifetime; placement new-expressions create elements 2, 0 and 1, each destroyed by its
// explicit destructor call
#include <new>
int d = 0;
struct S { int v; ~S() { d += v; } };
int main() { S* s = static_cast<S*>(operator new(3 * sizeof(S))); new (s + 2) S{4}; new (s) S{1}; new (s + 1) S{2}; int r = s[0].v + s[1].v * 10 + s[2].v * 100; s[1].~S(); s[0].~S(); s[2].~S(); operator delete(s); return r - 421 + d; }
