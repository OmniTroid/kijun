// expect: exit 3
// [expr.new]/9, /27, [except.ctor]/3 (S64): with a bound evaluated at run time, the constructor of an element the
// braced-init-list provides for throws: the elements already initialized are destroyed in reverse order, the later ones
// never constructed
extern "C" int putchar(int);
struct S { int i; S(int k) : i(k) { if (k == 3) throw 7; putchar('0' + i); } S() : i(9) { putchar('d'); } ~S() { putchar('~'); putchar('0' + i); } };
int main() {
  int n = 4;
  try { S* p = new S[n]{1, 2, 3}; delete[] p; } catch (int k) { putchar('\n'); return k - 4; }
  return 0;
}
// output: 12~2~1
