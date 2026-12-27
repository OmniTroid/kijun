// expect: exit 0
// [class.local]/1, [expr.typeid], [type.info]/2: the type_info object of a local class of main, its name
// Z4mainE1L (<local-name>, MODEL.md 14), compares equal to itself
#include <typeinfo>
int main() { struct L { }; return typeid(L) == typeid(L) ? 0 : 1; }
