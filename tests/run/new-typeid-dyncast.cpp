// expect: exit 4
// [expr.typeid]/4, [expr.dynamic.cast]/9 (S63): the dynamic type of an object a new-expression created
#include <typeinfo>
struct B { virtual ~B() {} };
struct D : B {};
int main() { B* p = new D; int r = typeid(*p) == typeid(D) ? 3 : 1; D* d = dynamic_cast<D*>(p); delete p; return r + (d != nullptr); }
