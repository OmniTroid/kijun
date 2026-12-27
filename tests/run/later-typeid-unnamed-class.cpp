// expect: not in the reference yet
// [expr.typeid], [type.info]/8: the name of the type_info object of an unnamed class of a namespace is not in
// the reference yet: the Itanium ABI leaves it unspecified (5.1.5.5), Clang gives 3$_0 and GCC ._anon_<n> (8._anon_3 here)
// (MODEL.md 14)
#include <typeinfo>
struct { int a; } x;
int main() { return typeid(x) == typeid(x) ? 0 : 1; }
