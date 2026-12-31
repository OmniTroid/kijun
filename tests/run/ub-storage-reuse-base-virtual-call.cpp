// expect: undefined
// [basic.life]/2, /7 (S74): a float in the storage of a polymorphic base class subobject ends it and d, their records of the dynamic
// type with them; a virtual call through the old pointer is a member function call for an object whose lifetime has ended
#include <new>
struct B { virtual int f() const { return 1; } int v = 0; };
struct D : B { int f() const override { return 2; } int w = 0; };
int main() { D d; B* pb = &d; new (pb) float(1.5f); int r = pb->f(); new (&d) D; return r; }
