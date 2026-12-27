// expect: exit 1
// expect param-end exit: exit 2
// [expr.call]/7, implementation-defined: a parameter of a class with a destructor that is not trivial is destroyed at
// the end of the full-expression under the policy's `itanium` choice (as Clang and GCC: f, g, then ~P), when its
// function exits under `--param-end exit` (S46: f, ~P, g).
extern "C" int putchar(int);
int s = 0;
void mark(int d) { s = s * 10 + d; putchar(48 + d); }
struct P { int v; ~P() { mark(v); } };
int f(P p) { mark(1); return p.v; }
int g(int x) { mark(2); return x; }
int main() { g(f(P{3})); return s == 123 ? 1 : s == 132 ? 2 : 0; }
