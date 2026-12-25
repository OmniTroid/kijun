// expect: undefined: a pointer to member applied to an object whose most derived object does not contain the member [expr.mptr.oper]/4
// [expr.mptr.oper]/4: `static_cast<int B::*>(&D::y)` applied to the B subobject of an E, a class also
// derived from B, whose most derived object does not contain D::y
struct B { int x; };
struct D : B { int y; };
struct E : B { int z; };
int main() { int B::* q = static_cast<int B::*>(&D::y); E e{}; B& b = e; return b.*q; }
