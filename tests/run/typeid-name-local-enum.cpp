// expect: exit 0
// [class.local]/1, [dcl.enum], [type.info]/8, [expr.typeid]/6: name() of local enumerations, unscoped and
// scoped, with a fixed underlying type, of main, of a free function and of a member function, and of
// their enumerators and pointers (<local-name>, MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S { void m() const { enum class G : long { g }; out(typeid(G).name()); out(typeid(G::g).name()); } };
void f(int) { enum B { b }; enum class C { c }; enum D : char { d }; out(typeid(B).name()); out(typeid(b).name());
  out(typeid(C).name()); out(typeid(D*).name()); out(typeid(const D).name()); }
int main() { enum M { m0 }; out(typeid(M).name()); out(typeid(m0).name()); f(0); S().m(); return 0; }
