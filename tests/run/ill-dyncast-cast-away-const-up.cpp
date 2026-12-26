// expect: ill-formed
// [expr.dynamic.cast]/1: an upcast that casts away constness, though /4 makes it the implicit conversion
struct A { virtual ~A() {} }; struct D : A { };
int main() { const D* dp = nullptr; A* a = dynamic_cast<A*>(dp); return a != nullptr; }
