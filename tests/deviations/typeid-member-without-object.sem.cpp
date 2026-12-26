// expect: exit 0
// [expr.prim.id.general]/4: an id-expression that denotes a non-static data member may be used in an
// unevaluated operand, which the operand of typeid is when it is not a glvalue of a polymorphic class type
// ([expr.typeid]/5), as it is of sizeof
#include <typeinfo>
struct S { int m; static bool t() { return typeid(m) == typeid(int); } };
int main() { return S::t() ? 0 : 1; }
