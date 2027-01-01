// [basic.def.odr]/9, [class.dtor]/14, [expr.typeid]/5 (S89): the operand of typeid of a class that is not polymorphic is unevaluated;
// is the destructor of its temporary potentially invoked?
// clang++|g++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?
// Clang 21.1.8 and GCC 16.2.0: linked, exit 0 at -O0 and -O2. kijun: exit 0 (tests/run/odr-dtor-declared-typeid.cpp)
#include <typeinfo>
struct S { ~S(); int v; };
int main() { return typeid(S{}) == typeid(S) ? 0 : 1; }
