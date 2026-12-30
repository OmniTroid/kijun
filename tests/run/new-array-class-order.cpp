// expect: exit 0
// [expr.new]/24, [dcl.init.general]/6.2, [expr.delete]/5 (S64): each element default-initialized by its constructor in
// order of increasing address, and destroyed by the array delete expression "in order of decreasing address (that is, in
// reverse order of the completion of their constructor)"; with a constant bound and with one evaluated at run time
extern "C" int putchar(int);
struct S { int i; S() : i(n++) { putchar('a' + i); } ~S() { putchar('A' + i); } static int n; };
int S::n = 0;
int main() {
  S* p = new S[3]; delete[] p;
  int k = 2;
  S* q = new S[k]; delete[] q;
  putchar('\n');
  return 0;
}
// output: abcCBAdeED
