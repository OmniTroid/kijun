// expect: ill-formed
// [expr.static.cast]/4: `static_cast<int D::*>(&B::x)` is the implicit conversion, which the
// inaccessible base class B makes ill-formed ([conv.mem]/2); only the cast notation ignores the access
// ([expr.cast]/4)
struct B { int x; };
struct D : private B { };
int main() { int D::* p = static_cast<int D::*>(&B::x); return p != 0; }
