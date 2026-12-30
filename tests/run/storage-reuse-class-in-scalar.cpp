// expect: exit 3
// [basic.life]/2, [expr.new]/10 (S69): an object of a class created in the storage of a long, which ends the long's lifetime;
// its block exit destroys no object (a scalar)
#include <new>
struct P { int a; int b; };
int main() { long l = 0; P* p = new (&l) P{1, 2}; return p->a + p->b; }
