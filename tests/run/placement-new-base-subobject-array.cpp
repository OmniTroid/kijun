// expect: exit 0
// [intro.object]/2, /7, [basic.life]/2 (S74; before, not in the reference yet): an array placement new-expression whose placement
// argument points to a base class subobject creates its array in a region of the derived object's storage
#include <new>
struct B { int v; };
struct D : B { int w; };
int main() { D d; d.v = 1; d.w = 2; B* p = new (static_cast<B*>(&d)) B[1]{{3}}; int r = p[0].v; new (&d) D; return r - 3; }
