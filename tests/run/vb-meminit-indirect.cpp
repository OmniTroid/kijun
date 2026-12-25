// expect: exit 75
// [class.base.init]/2: a mem-initializer-id may name a virtual base class that is an indirect base
// class; /7: the most derived class's initializes it, the intermediate classes' are ignored; a
// delegating constructor's target runs as the delegating constructor does (/6): D(int) delegates to
// D(), which initializes V only for a most derived object of class D
extern "C" int putchar(int);
struct V { int v; V(int x) : v(x) { putchar('0' + x); } };
struct A : virtual V { A() : V(1) { } };
struct D : A { D() : V(2) { } D(int) : D() { putchar('D'); } };
struct E : D { E() : D(0), V(5) { } };
int main() { D d(0); putchar('\n'); E e; putchar('\n'); return d.v * 10 + 50 + e.v; }
