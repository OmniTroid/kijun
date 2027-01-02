// expect: exit 3
// Itanium 5.1.6 (S93): a local class of a function with an adjusted parameter is named by the function's encoding with
// the adjusted parameter types, `Z1fPiE1L`, `Z1gPFiiEE1L`
#include <typeinfo>
bool eq(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return *a == *b; }
const char* f(int a[2]) { struct L { }; (void)a; return typeid(L).name(); }
const char* g(int h(int)) { struct L { }; (void)h; return typeid(L).name(); }
int main() { int x[2]; return eq(f(x), "Z1fPiE1L") + 2 * eq(g(nullptr), "Z1gPFiiEE1L"); }
