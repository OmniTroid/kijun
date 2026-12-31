// expect: undefined
// [basic.life]/2, /8 (S74): after a reuse of a polymorphic base class subobject's storage, a glvalue referring to it is the operand of
// typeid (/8's fourth bullet)
#include <new>
#include <typeinfo>
struct B { virtual ~B() {} int v = 0; };
struct D : B { int w = 0; };
int main() { D d; B* pb = &d; new (pb) float(1.5f); bool r = typeid(*pb) == typeid(D); new (&d) D; return r; }
