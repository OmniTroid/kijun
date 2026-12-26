// expect: exit 0
// [class.inhctor.init]/1 with [class.base.init]/7, /15: D inherits B(int) from its virtual base class B: for a
// complete D, B is initialized by B(int); for E, whose mem-initializer D(5) selects it for its D subobject, the B
// subobject is E's and E initializes it (by B()), and the invocation of B(int) is omitted
extern "C" int putchar(int);
struct B { int v; B() : v(1) { putchar('b'); } B(int x) : v(x) { putchar('B'); } };
struct D : virtual B { using B::B; int d = 7; };
struct E : D { E() : D(5) { putchar('e'); } };
int main() { D d(3); E e; putchar('\n'); return d.v == 3 && e.v == 1 && e.d == 7 ? 0 : 1; }
