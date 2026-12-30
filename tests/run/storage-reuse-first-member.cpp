// expect: exit 7
// [intro.object]/2 (S69): an int created at the address of `p` exactly overlays the storage of its member `p.a`, of its type,
// whose containing object is within its lifetime: it is `p.a`'s corresponding direct subobject, `p` stays within its lifetime
#include <new>
struct P { int a; int b; };
int main() { P p{1, 2}; int* q = new (&p) int(5); return *q == 5 ? p.a + p.b : 0; }
