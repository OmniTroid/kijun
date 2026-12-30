// expect: exit 5
// [intro.object]/3's second example (S69): `a.a` provides storage for `*b`, `b->b` for `*p`, which is nested within `a`
#include <new>
struct A { int pad; unsigned char a[32]; };
struct B { unsigned char b[16]; };
A a;
int main() { B* b = new (a.a + 8) B; int* p = new (b->b + 4) int(5); return *p; }
