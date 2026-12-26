// expect: exit 0
// [intro.execution]/5, [class.temporary]/4: one default member initializer with two temporaries: both destroyed at its end, in the
// reverse order of their construction, before m
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct D { int y = S().v + S().v; M m; };
int main() { D d; putchar('\n'); }
