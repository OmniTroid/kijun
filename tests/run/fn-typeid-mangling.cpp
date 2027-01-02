// expect: exit 7
// [expr.typeid], Itanium 5.1.5.3 (S93): the names of the `type_info` objects of function types with adjusted parameters,
// `FvPiE`, `FvPFiiEE`, `FiPKilE`, as Clang's and GCC's
#include <typeinfo>
bool eq(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return *a == *b; }
int main() { return eq(typeid(void(int[2])).name(), "FvPiE") + 2 * eq(typeid(void(int(int))).name(), "FvPFiiEE") + 4 * eq(typeid(int(const int[], long)).name(), "FiPKilE"); }
