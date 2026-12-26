// expect: exit 0
// [expr.dynamic.cast]/2, /9: a dynamic_cast to a reference type, a downcast that succeeds, in a program
// that does not include <typeinfo> (formerly later-dyncast-reference.cpp, before S33)
struct A { virtual ~A() {} }; struct D : A { };
int main() { D d; A& a = d; D& r = dynamic_cast<D&>(a); return &r != &d; }
