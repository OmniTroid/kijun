// expect: exit 25
// [class.base.init]/6, /7: a delegating constructor of a class with a virtual base class; its
// target initializes the virtual base class only for a most derived object of its class
extern "C" int putchar(int);
struct V { int v; V(int x) : v(x) { putchar('0' + x); } };
struct A : virtual V { A() : A(2) { putchar('A'); } A(int k) : V(k) { putchar('a'); } };
struct D : A { D() : V(5) { putchar('D'); } };
int main() { A a; putchar('\n'); D d; putchar('\n'); return a.v * 10 + d.v; }
