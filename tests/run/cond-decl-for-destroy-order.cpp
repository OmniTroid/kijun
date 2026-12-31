// expect: exit 2
// [stmt.for]/1, [stmt.while]/2 (note), [stmt.cont]: the variable a for statement's condition declares is created before
// each evaluation of the condition and destroyed after the expression (also after `continue`), when the condition yields
// false, and on `return` and an exception leaving the loop
extern "C" int putchar(int);
void pr(char c, int v) { putchar(c); putchar('0' + v); putchar(' '); }
struct S { int v; ~S() { pr('d', v); } };
int i = 0;
int f() { pr('c', i); return i; }
int g() { putchar('i'); putchar(' '); return --i; }
int h(int r) { if (r == 1) throw 5; return r; }
int run() {
  for (i = 3; const int& r = S{f()}.v; g()) { if (r == 2) continue; pr('b', r); }
  putchar('|');
  try { for (i = 3; const int& r = S{f()}.v; g()) { h(r); } } catch (int) { putchar('x'); }
  putchar('|');
  for (i = 3; const int& r = S{f()}.v; g()) { if (r == 2) return r; }
  return 0;
}
int main() { int r = run(); putchar('\n'); return r; }
