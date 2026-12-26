// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [class.default.ctor]/4: D's implicitly defined default constructor uses
// the default member initializer of y, a full-expression of its own: S() is destroyed before m is
// initialized (prints csm)
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct D { int y = S().v; M m; };
int main() { D d; putchar('\n'); }
