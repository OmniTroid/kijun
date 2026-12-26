// expect: exit 0
// [over.match.best.general]/2: C(int), a constructor for C, and A(int), a constructor for its base class A, both
// inherited by D, the parameters for all arguments of the same type: C(int) is better
extern "C" int putchar(int);
struct A { A() { putchar('a'); } A(int) { putchar('A'); } };
struct C : A { C() { } C(int) { putchar('C'); } };
struct E : A { using A::A; E() { } };
struct D : C, E { using C::C; using E::E; };
int main() { D d(1); putchar('\n'); return 0; }
