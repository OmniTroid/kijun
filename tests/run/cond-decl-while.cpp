// expect: exit 23
// [stmt.while]/2 and its note: the variable a while statement's condition declares is created before each evaluation of the
// condition and destroyed after each execution of the substatement, after `continue`, on `break` and `return`, when the
// condition yields false, and when an exception leaves the loop
extern "C" int putchar(int);
void pr(char c, int v) { putchar(c); putchar('0' + v); putchar(' '); }
struct S { int v; ~S() { pr('d', v); } };
int n = 0;
int f() { pr('c', n); return n--; }
int h(int r) { if (r == 1) throw 5; return r; }
int run() {
  int s = 0;
  n = 4;
  while (const int& r = S{f()}.v) { s += r; if (r == 3) continue; pr('b', r); if (r == 2) break; }
  putchar('|');
  n = 3;
  try { while (const int& r = S{f()}.v) { s += h(r); } } catch (int) { putchar('x'); }
  putchar('|');
  n = 3;
  while (int k = f()) s += k;
  putchar('|');
  n = 5;
  while (const int& r = S{f()}.v) { if (r == 3) return s + r; }
  return 0;
}
int main() { int r = run(); putchar('\n'); return r; }
