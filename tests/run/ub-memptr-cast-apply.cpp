// expect: undefined: a pointer to member applied to an object whose most derived object does not contain the member [expr.mptr.oper]/4
// [expr.mptr.oper]/4, the note of [expr.static.cast]/11: `static_cast<int B::*>(&D::y)` applied to a B
// that is not the base class subobject of a D
struct B { int x; };
struct D : B { int y; };
int main() { int B::* q = static_cast<int B::*>(&D::y); B b{}; return b.*q; }
