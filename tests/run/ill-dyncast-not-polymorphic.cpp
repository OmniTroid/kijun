// expect: ill-formed
// [expr.dynamic.cast]/5: a downcast from a class that is not polymorphic
struct A { int a; }; struct D : A { };
int main() { D d; A* ap = &d; D* p = dynamic_cast<D*>(ap); return p != nullptr; }
