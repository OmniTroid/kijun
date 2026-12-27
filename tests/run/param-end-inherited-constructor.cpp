// expect: exit 1
// expect rtl: exit 2
// expect param-end exit: exit 3
// expect param-end exit rtl: exit 4
// [expr.call]/7, [class.inhctor.init]/1: the parameters of an inherited constructor are initialized once, before the
// derived class's initialization, and destroyed at the end of the full-expression under `itanium`, when the
// initialization by the inherited constructor ends under `--param-end exit` (S46; inheritInto's keep, endParams), the
// reference member's temporary just after its parameter; in the reverse order of the parameters' construction, which
// --order decides.
extern "C" int putchar(int);
int s = 0;
void mark(int d) { s = s * 10 + d; putchar(48 + d); }
struct P { int v; ~P() { mark(v); } };
struct M { int v; ~M() { mark(v); } };
struct T0 { const M& m; };
struct B { int x; B(P p, T0 t) : x(p.v + t.m.v) { mark(1); } };
struct D : B { using B::B; };
int g(int x) { mark(2); return x; }
int main() { g(D(P{3}, T0{M{4}}).x); return s == 1243 ? 1 : s == 1234 ? 2 : s == 1432 ? 3 : s == 1342 ? 4 : 0; }
