// expect: exit 3
// [expr.new]/9, /27, [except.ctor]/3 (S64): the constructor of an element initialized as /9's hypothetical element throws:
// the elements the braced-init-list initialized and the earlier hypothetical ones are destroyed in reverse order
extern "C" int putchar(int);
struct S { int i; S(int k) : i(k) { putchar('0' + i); } S() : i(m++) { if (i == 6) throw 7; putchar('0' + i); } ~S() { putchar('~'); putchar('0' + i); } static int m; };
int S::m = 5;
int main() {
  int n = 4;
  try { S* p = new S[n]{1, 2}; delete[] p; } catch (int k) { putchar('\n'); return k - 4; }
  return 0;
}
// output: 125~5~2~1
