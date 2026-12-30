// expect: undefined
// [basic.life]/8, [intro.object]/13 (S71): the array of S (not an implicit-lifetime class) the arithmetic chose: element 0, which
// no placement new-expression created, is outside its lifetime under every choice (no S is created implicitly)
#include <new>
struct S { int v; ~S() {} };
int main() { S* s = static_cast<S*>(operator new(2 * sizeof(S))); new (s + 1) S{2}; int r = s[0].v; operator delete(s); return r; }
