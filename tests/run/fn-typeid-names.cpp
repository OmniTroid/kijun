// expect: exit 7
// [expr.typeid] (S93): `typeid(void(int))`, `typeid(int(int, long))` and `typeid(void())` name the function types
// `FviE`, `FiilE`, `FvvE`
#include <typeinfo>
bool eq(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return *a == *b; }
int main() { return eq(typeid(void(int)).name(), "FviE") + 2 * eq(typeid(int(int, long)).name(), "FiilE") + 4 * eq(typeid(void()).name(), "FvvE"); }
