// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [dcl.init.list]/3: X x{} of a class that is not an aggregate (a private member, a
// base class with a user-declared constructor, a virtual function) value-initializes it through its implicit or
// defaulted default constructor
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct P { int y = S().v; M m; private: int z; };
struct Z {};
struct Q : Z { int y = S().v; M m; Q() = default; };
struct R { int y = S().v; M m; virtual void f() {} };
int main() { P p{}; putchar('|'); P p2 = P(); putchar('|'); Q q{}; putchar('|'); R r{}; putchar('\n'); }
