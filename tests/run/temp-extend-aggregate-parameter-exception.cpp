// expect: exit 0
// expect rtl: exit 0
// [class.temporary]/6, [except.ctor]/3, [expr.call]/7, /8: an exception leaving a later parameter's initialization
// destroys the earlier parameter with its temporary (Clang initializes the parameters left to right; GCC right to left,
// so the exception comes first); one leaving the parameter's own initialization destroys the temporary its reference
// member extended, the parameter not being constructed; one leaving the body destroys the parameter and its temporary
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct T1 { const M& m; ~T1() { putchar('t'); } };
struct T2 { const M& m; int k; };
M th() { throw 5; }
int ti() { throw 6; }
int f(T1 a, T1 b) { putchar('f'); return a.m.v; }
int g(T2 t) { return t.k; }
int k(T1 t) { putchar('k'); throw 7; }
int main() {
  try { f(T1{M{1}}, T1{th()}); } catch (int) { putchar('c'); }
  putchar('|');
  try { g(T2{M{2}, ti()}); } catch (int) { putchar('c'); }
  putchar('|');
  try { k(T1{M{3}}); } catch (int) { putchar('c'); }
  putchar('\n');
  return 0;
}
