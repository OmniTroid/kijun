// expect: ill-formed
// [conv.mem]/2, [expr.type]/3: in the initializer of a static data member, not a complete-class
// context ([class.mem.general]/8), D is incomplete, so `&B::x` does not convert to `int D::*`, the
// composite pointer type of the comparison
struct B { int x; };
struct D : B { int y; static const bool b = &B::x == &D::y; };
int main() { return D::b; }
