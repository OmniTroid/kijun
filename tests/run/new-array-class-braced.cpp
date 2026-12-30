// expect: exit 0
// [expr.new]/9, /24, [dcl.init.aggr]/6.2 (S64): the elements the braced-init-list provides for initialized from its
// clauses, the others copy-initialized from an empty initializer list (here the default constructor); with a bound
// evaluated at run time the remainder as /9's hypothetical element
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('0' + v); } S() : v(9) { putchar('d'); } ~S() { putchar('~'); } };
int main() {
  S* p = new S[3]{S(1), 2}; delete[] p;
  putchar('|');
  int n = 4;
  S* q = new S[n]{3, 4}; int s = q[3].v; delete[] q;
  putchar('\n');
  return s - 9;
}
