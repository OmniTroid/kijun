// expect: not in the reference yet
// [expr.typeid], [type.info]: the name of the type_info object of a local class (<local-name> of the Itanium
// ABI, MODEL.md 14) is not in the reference yet
#include <typeinfo>
int main() { struct L { }; return typeid(L) == typeid(L) ? 0 : 1; }
