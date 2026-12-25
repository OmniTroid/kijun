// expect: exit 2
// [dcl.init.general]/9: value-initialization of a class whose default constructor is not
// user-provided zero-initializes it, then default-initializes it, the constructor not being trivial
// ([class.default.ctor]/3: the class has a virtual function); also for an element of an aggregate
struct A { virtual int f() { return 1; } int x; int y; };
struct B { A a[2]; int z; };
int main() { A a{}; A b = A(); B c{}; return a.x + a.y + b.x + c.a[1].x + c.z + a.f() + c.a[0].f(); }
