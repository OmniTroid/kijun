// expect: ill-formed
// [expr.dynamic.cast]/1, [expr.const.cast]/6: a downcast that casts away constness
struct A { virtual ~A() {} }; struct D : A { };
int main() { const A* ap = nullptr; D* d = dynamic_cast<D*>(ap); return d != nullptr; }
