// expect: exit 0
// [namespace.udecl]/13, [class.qual]/1: the constructors of B, looked up as B's, include those it inherits, so C
// inherits A(int) through B; [class.inhctor.init]/1: B is initialized as by its defaulted default constructor,
// except its A subobject, by A(int)
extern "C" int putchar(int);
struct A { int a; A(int x) : a(x) { putchar('A'); } };
struct B : A { using A::A; int b = 2; };
struct C : B { using B::B; int c = 3; };
int main() { C c(1); putchar('\n'); return c.a == 1 && c.b == 2 && c.c == 3 ? 0 : 1; }
