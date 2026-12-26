// expect: exit 0
// [expr.typeid]/5, [expr.prim.id.general]/4: in an unevaluated operand a non-static data member may be named
// without an object (in a non-static member function, where GCC also accepts it: catalogue
// typeid-member-without-object for a static one); [expr.typeid]/2: a pointer to an incomplete class is fine
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct X;
X* px();
struct S { int m; const std::type_info& t() const { return typeid(S::m); } };
int main() { S s; out(s.t().name()); out(typeid(X*).name()); out(typeid(px()).name()); return 0; }
X* px() { return nullptr; }
