// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [dcl.fct.def.default]: a defaulted default constructor, for D d; and D e{}
// (not an aggregate: value-initialization, [dcl.init.list]/3)
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct D { int y = S().v; M m; D() = default; };
int main() { D d; putchar('|'); D e{}; putchar('\n'); }
