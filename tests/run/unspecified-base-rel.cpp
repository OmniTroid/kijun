// expect: unspecified: relational comparison of pointers not ordered by [expr.rel]/4
// [expr.rel]/4: a member of the base class subobject and a member of the derived class are not members of one object
struct B { int b; }; struct D : B { int d; }; int main() { D x{}; return (void*)&x.b < (void*)&x.d; }
