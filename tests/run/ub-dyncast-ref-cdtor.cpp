// expect: undefined
// [class.cdtor]/6: in B's constructor, the operand refers to the object under construction and its static
// type, A, is not B or a base class of B
#include <typeinfo>
struct V { virtual ~V() {} };
struct A : virtual V { };
struct B : virtual V { B(A& a) { dynamic_cast<B&>(a); } };
struct D : A, B { D() : B(static_cast<A&>(*this)) { } };
int main() { D d; return 0; }
