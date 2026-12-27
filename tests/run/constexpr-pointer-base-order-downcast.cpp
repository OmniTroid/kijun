// expect: exit 3
// [expr.static.cast]/10, /2, [basic.start.static]/2: a static_cast of a pointer to a base class subobject of a static
// object back to the derived class, and of an lvalue, is a constant expression (S46).
struct B { int b; };
struct D : B { int d; };
int f();
int x = f();
D d;
D* q = static_cast<D*>(static_cast<B*>(&d));
D* r = &static_cast<D&>(static_cast<B&>(d));
int f() { return (q == &d) + 2 * (r == &d); }
int main() { return x; }
