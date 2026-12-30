// expect: not in the reference yet
// [basic.life]/2 (S69): a float created in the storage of an object of a derived class: the subobjects of base classes in the
// storage reused are not modelled yet
#include <new>
struct B { int b; };
struct D : B { int d; };
int main() { D d; d.b = 1; d.d = 2; float* f = new (&d.d) float(1.5f); return *f > 1 ? 0 : 1; }
