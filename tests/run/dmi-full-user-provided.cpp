// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [class.base.init]/7: a user-provided constructor's mem-initializer with a braced list and
// default member initializers with braced lists are each one full-expression: both temporaries are destroyed
// at its end (prints ccss for each)
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct A { int a, b; };
struct D1 { A x = {S().v, S().v}; D1() {} };
struct D2 { A x; D2() : x{S().v, S().v} {} };
struct D3 { int a[2] = {S().v, S().v}; D3() {} };
struct D4 { int a[2] = {S().v, S().v}; M m; };
struct D5 { A x = {S().v, S().v}; };
int main() { D1 d1; putchar('|'); D2 d2; putchar('|'); D3 d3; putchar('|'); D4 d4; putchar('|'); D5 d5; putchar('\n'); }
