// expect: undefined
// [basic.life]/2, /8 (S74): D's member c lies in the tail padding of its base class B (Itanium, B not POD for the purpose of layout);
// a complete B created in the base class subobject's storage occupies sizeof(B) bytes, so it ends d.c too, and reading d.c is undefined
#include <new>
struct B { int a; short b; B() : a(1), b(2) {} };
struct D : B { short c; D() : c(3) {} };
int main() { static_assert(sizeof(D) == sizeof(B)); D d; new (static_cast<B*>(&d)) B; int r = d.c; new (&d) D; return r - 3; }
