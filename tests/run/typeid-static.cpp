// expect: exit 0
// [expr.typeid]/1: the type_info objects have static storage duration and are initialized before any
// dynamic initialization: references to them bound in constant initialization at namespace scope and read
// in a constructor run by a dynamic initialization ([basic.start.static]/2); one object per type
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct D {};
const std::type_info& g = typeid(D);
const std::type_info& h = typeid(const D&);
struct S { S() { out(g.name()); out(&g == &h ? "same" : "other"); } } s;
int main() { const std::type_info& r = typeid(int); out(r.name()); return &g == &typeid(D) ? 0 : 1; }
