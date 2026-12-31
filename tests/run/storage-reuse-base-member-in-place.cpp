// expect: exit 0
// [basic.life]/2, [intro.object]/2 (S74; before, not in the reference yet): after a float in d.c's storage (a region allocation of d's
// storage), an int created in place of d.a, a member of the base class subobject: the walk of the other allocations of d's storage
// (the float's) finds nothing it overlaps; a D created at &d replaces d
#include <new>
struct B { int a; };
struct D : B { int c; };
int main() { D d{{1}, 3}; new (&d.c) float(1); new (&d.a) int(5); new (&d) D{{1}, 3}; return d.a + d.c - 4; }
