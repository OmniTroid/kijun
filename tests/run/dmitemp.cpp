// expect: exit 0
// [intro.execution]/5, [class.temporary]/4: the probe of S29 (prints sm)
extern "C" int putchar(int);
struct S { int v = 1; ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct D { int y = S().v; M m; };
int main() { D d; putchar('\n'); return 0; }
