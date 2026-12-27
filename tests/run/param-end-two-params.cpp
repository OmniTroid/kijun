// expect: exit 1
// expect rtl: exit 2
// expect param-end exit: exit 3
// expect param-end exit rtl: exit 4
// [expr.call]/7: "parameters are always destroyed in the reverse order of their construction", which the order of
// their initializations decides ([expr.call]/8, the policy's --order): at the end of the full-expression under
// `itanium` (after g), when f exits under `--param-end exit` (before g) (S46).
extern "C" int putchar(int);
int s = 0;
void mark(int d) { s = s * 10 + d; putchar(48 + d); }
struct P { int v; ~P() { mark(v); } };
int f(P a, P b) { mark(1); return a.v + b.v; }
int g(int x) { mark(2); return x; }
int main() {
  g(f(P{3}, P{4}));
  return s == 1243 ? 1 : s == 1234 ? 2 : s == 1432 ? 3 : s == 1342 ? 4 : 0;
}
