// expect: undefined
// [expr.typeid]/3 names only `*e`: `p[0]` with `p` the null pointer value is an undefined subscript
// ([expr.sub], [expr.add]/4), not a std::bad_typeid
#include <typeinfo>
struct A { virtual ~A() {} };
int main() { A* p = nullptr; try { typeid(p[0]); } catch (...) { return 1; } return 0; }
