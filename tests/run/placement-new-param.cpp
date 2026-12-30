// expect: exit 9
// [basic.life]/10, /11 for a parameter, destroyed explicitly and created again in its storage: its implicit destruction
// ([expr.call]/7) destroys the new object ("dd": the explicit call's, then the parameter's)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) {} S(const S& o) : v(o.v) {} ~S() { putchar('d'); } };
int f(S s) { s.~S(); new (&s) S(9); return s.v; }
int main() { return f(S(1)); }
