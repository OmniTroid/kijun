// expect: exit 0
// [intro.execution]/5, [class.temporary]/4: E's implicit constructor performed within D's, and D's within F's
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct E { int y = S().v; };
struct D { E e; M m; };
struct F { D d; };
int main() { D d; putchar('|'); F f; putchar('\n'); }
