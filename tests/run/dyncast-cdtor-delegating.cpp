// expect: exit 0
// [class.cdtor]/6, [class.base.init]/6: in a delegating constructor's body the object is still under
// construction (MODEL.md 9.1), considered a most derived object of its class
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct D : A { D(int) {} D() : D(1) { putchar(dynamic_cast<D*>(static_cast<A*>(this)) == this ? 'y' : 'n'); } };
struct E : D { };
int main() { E e; putchar(dynamic_cast<E*>(static_cast<A*>(&e)) == &e ? 'y' : 'n'); putchar('\n'); return 0; }
