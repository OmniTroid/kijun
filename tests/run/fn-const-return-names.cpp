// expect: exit 7
// [dcl.fct]/1, Itanium 5.1.5.3 (S93; before, a stop): the names of function types with a const-qualified return type,
// `FKivE`, `FK1SiE`, `PFK1SvE`, as Clang's and GCC's, and `const int()` is not `int()`
#include <typeinfo>
bool eq(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return *a == *b; }
struct S { int v; };
typedef const int CI;
const S g() { return S{1}; }
int main() { return eq(typeid(CI()).name(), "FKivE") + 2 * eq(typeid(const S(int)).name(), "FK1SiE") + 4 * eq(typeid(&g).name(), "PFK1SvE") + 8 * (typeid(CI()) == typeid(int())); }
