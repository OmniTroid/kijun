// expect: unspecified: relational comparison of pointers not ordered by [expr.rel]/4
// [expr.rel]/4: members of two different base class subobjects are not members of one object, so
// neither pointer is required to compare greater than the other
struct X { int x; };
struct Y { int y; };
struct D : X, Y { };
int main() { D d; return &d.x < &d.y; }
