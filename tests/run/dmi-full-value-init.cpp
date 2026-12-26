// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [dcl.init.general]/9: value-initialization, D() and D d = D(), zero-initializes and
// then calls the implicit default constructor, whose default member initializers are full-expressions
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct D { int y = S().v; M m; };
int main() { D(); putchar('|'); D d = D(); putchar('\n'); }
