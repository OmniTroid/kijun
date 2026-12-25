// expect: exit 0
// expect rtl: exit 0
// A default argument is evaluated where its parameter has no argument ([dcl.fct.default]/1, /9),
// among the arguments whose initializations [expr.call]/8 leaves in an open order: "ad" or "da".
extern "C" int putchar(int);
int p(int c) { putchar(c); return c; }
int f(int a, int b = p('d')) { return a + b; }
int main() {
  int r = f(p('a'));
  putchar('\n');
  return r == 'a' + 'd' ? 0 : 1;
}
