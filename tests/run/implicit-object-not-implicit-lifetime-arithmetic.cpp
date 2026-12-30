// expect: exit 0
// [intro.object]/13, [expr.add]/4, [basic.types.general]/8 (S71; before, a stop): pointer arithmetic on a pointer to a class that
// is not an implicit-lifetime class into storage operator new returned: an array of the class is an implicit-lifetime type, so
// implicit object creation creates the maximal one, its elements' lifetimes not begun; the placement new-expression creates
// element 1 ([intro.object]/2), its destructor ends it
#include <new>
struct S { int v; ~S() {} };
int main() { S* s = static_cast<S*>(operator new(2 * sizeof(S))); S* s1 = s + 1; new (s1) S{2}; int r = s1->v; s1->~S(); operator delete(s); return r - 2; }
