// expect: exit 0
// [dcl.typedef]/4 does not apply: an unnamed class and an unnamed enumeration defined after static constexpr in a
// member-declaration are unnamed members, numbered as such in their type_info names (Itanium C++ ABI's Ut_)
#include <typeinfo>
struct O5 { static constexpr struct { int a; } s{5}; static constexpr enum { u, v } e = v; };
bool same(const char* a, const char* b) {
  while (*a && *a == *b) { a++; b++; }
  return *a == *b;
}
int main() { return !same(typeid(O5::s).name(), "N2O5Ut_E") + 2 * !same(typeid(O5::e).name(), "N2O5Ut0_E"); }
