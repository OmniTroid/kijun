// expect: exit 0
// expect rtl: exit 0
// [expr.call]/7: the parameters are destroyed in the reverse order of their construction,
// whichever order [expr.call]/8 gives the construction: "AB ba" or "BA ab".
extern "C" int putchar(int);
struct X {
  int c;
  X(int k) : c(k) { putchar(k - 32); }
  X(const X& o) : c(o.c) { putchar(o.c - 32); }
  ~X() { putchar(c); }
};
int f(X, X) { putchar(' '); return 0; }
int main() {
  f(X('a'), X('b'));
  putchar('\n');
  return 0;
}
