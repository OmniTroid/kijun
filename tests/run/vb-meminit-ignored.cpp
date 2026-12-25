// expect: exit 109
// [class.base.init]/7: a mem-initializer for a virtual base class is ignored, its argument not
// evaluated, in a constructor of a class that is not the most derived class; the most derived class
// initializes the virtual base, by its own mem-initializer (D) or by default-initialization (E)
extern "C" int putchar(int);
int say(int c) { putchar(c); return c; }
struct V { int v; V(int x) : v(x) { putchar('V'); } V() : v(9) { putchar('v'); } };
struct A : virtual V { A() : V(say('a')) { putchar('A'); } };
struct B : virtual V { B() : V(say('b')) { putchar('B'); } };
struct D : A, B { D() : V(say('d')) { putchar('D'); } };
struct E : A, B { };
int main() { D d; putchar('\n'); E e; putchar('\n'); A a; putchar('\n'); return d.v + e.v; }
