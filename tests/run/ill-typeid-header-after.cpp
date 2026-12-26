// expect: ill-formed
// [expr.typeid]/8: the declaration of std::type_info in <typeinfo> must precede the typeid expression
// ([basic.lookup.general]/2); an inclusion after it is too late
void f() { typeid(int); }
#include <typeinfo>
int main() { f(); return 0; }
