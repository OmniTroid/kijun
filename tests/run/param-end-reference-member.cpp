// expect: exit 1
// expect param-end exit: exit 2
// [expr.call]/7, [class.temporary]/6, /11: the temporary a by-value parameter's reference member binds persists for
// the parameter's lifetime: destroyed just after it, at the end of the full-expression under `itanium` (S45: f, g,
// ~M), when f exits under `--param-end exit` (S46: f, ~M, g; State.ownedBy, endParams).
extern "C" int putchar(int);
int s = 0;
void mark(int d) { s = s * 10 + d; putchar(48 + d); }
struct M { int v; ~M() { mark(v); } };
struct T0 { const M& m; };
int f(T0 t) { mark(1); return t.m.v; }
int g(int x) { mark(2); return x; }
int main() { g(f(T0{M{3}})); return s == 123 ? 1 : s == 132 ? 2 : 0; }
