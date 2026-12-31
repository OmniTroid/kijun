// expect: undefined
// [basic.life]/2, /8, /9 (S74): the B created in the storage of d's base class subobject does not transparently replace it (a base
// class subobject is potentially-overlapping, [intro.object]/2, /7), so d.v still names the old member, whose lifetime ended
#include <new>
struct B { int v; };
struct D : B { int w; };
int main() { D d; d.v = 1; d.w = 2; new (static_cast<B*>(&d)) B{3}; int r = d.v; new (&d) D; return r - 3; }
