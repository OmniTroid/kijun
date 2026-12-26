// expect: exit 0
// [class.base.init]/18: after the mem-initializers for the base classes, in a member's initializer, the
// cast is defined and finds D
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct D : A { char c; D() : c(dynamic_cast<D*>(static_cast<A*>(this)) == this ? 'y' : 'n') {} };
int main() { D d; putchar(d.c); putchar('\n'); return 0; }
