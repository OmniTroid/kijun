// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [class.inhctor.init]/1: an inherited constructor initializes D's members as its
// defaulted default constructor would, each default member initializer a full-expression of its own; through
// a chain; and with a virtual base class
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct B { B(int) {} };
struct D : B { using B::B; int y = S().v; M m; };
struct C : B { using B::B; int y = S().v; };
struct E : C { using C::C; M m; };
struct V { V(int) {} int y = S().v; };
struct W : virtual V { using V::V; int z = S().v; M m; };
struct X : W { using W::W; M n; };
int main() { D d(1); putchar('|'); E e(1); putchar('|'); X x(1); putchar('\n'); }
