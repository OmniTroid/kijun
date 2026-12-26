// expect: undefined
// [class.base.init]/18: typeid of the object under construction in a mem-initializer, before the
// mem-initializers for base classes have completed
#include <typeinfo>
struct V { virtual void f() {} };
struct B { B(int) {} };
struct D : V, B { D() : B(h(*this)) {} static int h(D& d) { return typeid(d) == typeid(D); } };
int main() { D d; return 0; }
