// expect: exit 1
// expect rtl: exit 1
// expect param-end exit: exit 1
// [expr.call]/7, /8, [except.ctor]/2: an exception leaving the initialization of the second parameter (under --order
// ltr, after the first's) destroys the first, which f never entered, with the full-expression's objects, in the
// reverse order of the completion of their construction: X's temporary (5), then the parameter (3), under either
// choice (S46; under `--param-end exit` the machine had destroyed the parameter first); under rtl the first parameter
// is not yet initialized.
extern "C" int putchar(int);
int s = 0;
void mark(int d) { s = s * 10 + d; putchar(48 + d); }
struct P { int v; ~P() { mark(v); } };
struct X { int v; ~X() { mark(v); } };
int thrower(int v) { if (v == 5) throw 0; return v; }
int f(P p, int) { mark(1); return p.v; }
int main() {
  try { f(P{3}, thrower(X{5}.v)); } catch (int) { mark(2); }
  return s == 532 || s == 52 ? 1 : 0;
}
