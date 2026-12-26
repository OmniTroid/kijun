// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [dcl.init.aggr]/6: A a{} copy-initializes n from {}, which value-initializes N, not an
// aggregate, by its implicit constructor: N's default member initializer is a full-expression of its own
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct N { int y = S().v; M m; private: int z; };
struct A { N n; };
int main() { A a{}; putchar('\n'); }
