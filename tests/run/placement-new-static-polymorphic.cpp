// expect: exit 2
// [basic.life]/10, /11 for an object of a polymorphic class with static storage duration: destroyed explicitly, created
// again, and destroyed at termination ([basic.start.term]/1) by its virtual destructor ("dDdD": the destructors at the
// explicit call, then at termination)
#include <new>
extern "C" int putchar(int);
struct B { virtual int f() { return 1; } virtual ~B() { putchar('D'); } };
struct D : B { int f() override { return 2; } ~D() { putchar('d'); } };
D d;
int main() { B* b = &d; b->~B(); new (&d) D; return b->f(); }
