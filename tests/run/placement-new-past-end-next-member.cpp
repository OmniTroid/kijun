// expect: exit 8
// [intro.object]/2 (S69, docs/UNCLEAR.md; before, not in the reference yet): a placement argument past the end of `s.a` represents
// the address of `s.b`; the int created there exactly overlays the storage of `s.b`, of its type, whose containing object is within
// its lifetime, so it is `s.b`'s corresponding direct subobject and `s.b` designates it
#include <new>
struct S { int a[2]; int b; };
int main() { S s{{1, 2}, 3}; int* p = new (s.a + 2) int(4); return *p + s.b; }
