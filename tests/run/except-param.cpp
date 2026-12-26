// expect: exit 65
// expect rtl: exit 65
// [expr.call]/7, [except.ctor]/2: a parameter constructed before an argument's initialization throws is
// destroyed, the throwing one is not; a function body that throws destroys its parameters (at the end of
// the full-expression of the call, as the policy says); parameters are initialized in the order the
// policy gives ([expr.call]/8), so the output depends on it.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { putchar('+'); putchar(c); } T(const T& o) : c(o.c + 1) { putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
T mk(char c) { if (c == 'x') throw 1; return T(c); }
int f(T a, T b) { putchar('f'); throw 2; }
int g(T a, int b) { return 0; }
int thr() { throw 3; }
int main() {
  int r = 0;
  try { f(T('a'), mk('x')); } catch (int e) { r += e; putchar('!'); }
  putchar('|');
  try { f(T('a'), T('b')); } catch (int e) { r += e * 10; putchar('!'); }
  putchar('|');
  try { g(T('c'), thr()); } catch (int e) { r += e * 100 % 256; putchar('!'); }
  return r % 256;
}
