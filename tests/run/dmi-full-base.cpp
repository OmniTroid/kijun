// expect: exit 0
// [intro.execution]/5, [class.temporary]/4: a base class subobject's default member initializer, by D's implicit constructor
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct E { int y = S().v; };
struct D : E { M m; };
int main() { D d; putchar('\n'); }
