// expect: ill-formed
// [expr.const.core]/2, /9, [dcl.pre]/13: typeid of a member subobject of a variable not usable in constant expressions in
// the condition of a static_assert-declaration; also /9's example's reading (S50)
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
struct H { int i; D d; };
H h;
static_assert(typeid(h.d) == typeid(D));
int main() { return 0; }
