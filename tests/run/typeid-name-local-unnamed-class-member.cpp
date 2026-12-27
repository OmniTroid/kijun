// expect: exit 0
// [class.local]/1, [type.info]/8, [expr.typeid]/6: name() of local classes of member functions of unnamed member
// classes (the function's class an <unnamed-type-name>, Ut_ and Ut1_ after an anonymous union) and of a union
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S { struct { void f() const { struct A {}; out(typeid(A).name()); } } m; union { int u; }; struct { void g() { struct A {}; out(typeid(A).name()); } int v; } n; };
union U { int a; void f() { struct A {}; out(typeid(A).name()); } };
int main() { S s{}; s.m.f(); s.n.g(); U u{}; u.f(); return 0; }
