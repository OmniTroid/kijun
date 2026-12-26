// expect: exit 0
// [class.inhctor.init]/2, its example: D2 d2(0) initializes the virtual base class B, which initializes its A
// subobject by A(0), then V1 and V2 as by their defaulted default constructors; P p(0) uses M(0) for N's base
// class subobject and M() for O's
extern "C" int putchar(int);
struct A { int a; A(int x) : a(x) { putchar('A'); } };
struct B : A { using A::A; };
struct C1 : B { using B::B; };
struct C2 : B { using B::B; };
struct D1 : C1, C2 { using C1::C1; using C2::C2; };
struct V1 : virtual B { using B::B; };
struct V2 : virtual B { using B::B; };
struct D2 : V1, V2 { using V1::V1; using V2::V2; };
D2 d2(7);
struct M { int m; M() : m(1) { putchar('m'); } M(int x) : m(x) { putchar('M'); } };
struct N : M { using M::M; };
struct O : M { };
struct P : N, O { using N::N; using O::O; };
P p(5);
int main() { putchar('\n'); return d2.a == 7 && static_cast<N&>(p).m == 5 && static_cast<O&>(p).m == 1 ? 0 : 1; }
