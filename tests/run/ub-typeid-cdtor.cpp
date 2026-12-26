// expect: undefined
// [class.cdtor]/5's example: typeid(*a) in B's constructor, `a` referring to the A subobject of the D under
// construction: A is not a base class of B
#include <typeinfo>
struct V { virtual void f() {} };
struct A : virtual V { };
struct B : virtual V { B(V*, A*); };
struct D : A, B { D() : B((A*)this, this) { } };
B::B(V*, A* a) { typeid(*a); }
int main() { D d; return 0; }
