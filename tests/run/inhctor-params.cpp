// expect: exit 0
// expect rtl: exit 0
// [class.inhctor.init]/1, [expr.call]/7: the parameters of class type are initialized before any part of D,
// and only once (no second copy into B's constructor); destroyed as a call's parameters, at the end of the
// full-expression (Itanium C++ ABI), after the last part of D
extern "C" int putchar(int);
struct S { char c; S(char x) : c(x) { putchar('s'); putchar(c); } S(const S& o) : c(o.c) { putchar('k'); } ~S() { putchar('~'); putchar(c); } };
struct M { M() { putchar('m'); } ~M() { putchar('M'); } };
struct B { B(S a, S b) { putchar('B'); putchar(a.c); putchar(b.c); } ~B() { putchar('b'); } };
S mk(char c) { return S(c); }
int f() { putchar('f'); return 1; }
struct D : B { using B::B; M m; int y = f(); };
int main() { { D d(mk('x'), mk('y')); putchar('|'); } putchar('\n'); return 0; }
