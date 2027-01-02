// expect: exit 0
// [expr.sizeof], [expr.typeid] (S92): the size of a pointer to function; the type_info objects of pointer to function types,
// whose names are their Itanium mangled names (`PFiiE`, the policy of DESIGN.md component 12), equal for one type
#include <typeinfo>
int g(int x) { return x; }
bool same(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
int main() {
  int (*p)(int) = g;
  return sizeof(p) == sizeof(void*) && sizeof(&g) == sizeof(p) && same(typeid(p).name(), "PFiiE") &&
             typeid(p) == typeid(int (*)(int)) && same(typeid(int (&)(int)).name(), "FiiE") &&
             same(typeid(int (*)(int (*)(long))).name(), "PFiPFilEE")
           ? 0 : 1;
}
