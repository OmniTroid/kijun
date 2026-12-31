// expect: undefined
// [basic.life]/11 (S74): the B created in the storage of d's base class subobject ends d's lifetime; at block exit the implicit
// destructor call of d, of a class with a non-trivial destructor, takes place with no object of its type in that storage
#include <new>
extern "C" int putchar(int);
struct B { int v; };
struct D : B { int w; ~D() { putchar('~'); } };
int main() { { D d; d.v = 1; d.w = 2; B* p = new (static_cast<B*>(&d)) B{3}; if (p->v != 3) return 1; } return 0; }
