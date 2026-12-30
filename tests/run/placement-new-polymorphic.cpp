// expect: exit 2
// [basic.life]/10 for an object of a polymorphic class: destroyed and created again, its record of the dynamic type set by
// the new object's constructor, so a virtual call through a pointer to its base class subobject calls D::f
#include <new>
struct B { virtual int f() { return 1; } virtual ~B() {} };
struct D : B { int f() override { return 2; } };
int main() { D d; d.~D(); new (&d) D; B* b = &d; return b->f(); }
