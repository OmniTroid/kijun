// expect: exit 1
// [conv.ptr]/3, [basic.start.static]/2: a pointer to an empty base class subobject is a constant expression too (S46).
struct E {};
struct B { int b; };
struct D : E, B { int d; };
int f();
int x = f();
D d;
E* p = &d;
int f() { return p == static_cast<E*>(&d); }
int main() { return x; }
