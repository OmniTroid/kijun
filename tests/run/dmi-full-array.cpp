// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [dcl.init.aggr]/2: each element's implicit constructor, the array a member and a variable
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct D { int y = S().v; };
struct A { D a[2]; M m; M n; };
int main() { A x; putchar('|'); D b[2]; putchar('\n'); }
