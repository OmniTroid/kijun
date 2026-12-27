// expect: ill-formed
// [expr.rel]/4: a member of a base class subobject and a member of the derived class
struct A { int x; };
struct D : A { int z; };
D d;
static_assert(&d.x < &d.z);
int main() { return 0; }
