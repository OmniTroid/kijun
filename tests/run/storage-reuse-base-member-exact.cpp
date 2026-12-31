// expect: exit 0
// [intro.object]/2, [basic.life]/9, /10 (S74; before, not in the reference yet): an int created at the address past the end of d.a,
// d.b's storage, a member of a base class subobject: d.b, not potentially-overlapping, of its type, its containing object d.B within
// its lifetime, is the object it replaces (S69's [I] on a past-the-end argument), so d.b names it and d keeps its lifetime
#include <new>
struct B { int a; int b; };
struct D : B { int c; };
int main() { D d{{1, 2}, 3}; int* p = new (&d.a + 1) int(7); return d.b == 7 && p == &d.b && d.c == 3 ? 0 : 1; }
