// expect: exit 0
// [expr.typeid]/5: the operand of typeid of a class that is not polymorphic is unevaluated: the temporary is not created and
// its destructor not odr-used (MODEL.md 14's S89 [I], docs/UNCLEAR.md's [basic.def.odr]/9 entry)
#include <typeinfo>
struct S { ~S(); int v; };
int main() { return typeid(S{}) == typeid(S) ? 0 : 1; }
