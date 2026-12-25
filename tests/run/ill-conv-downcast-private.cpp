// expect: ill-formed
// [expr.static.cast]/10: a static_cast to a pointer to a derived class needs an accessible base
struct B { int b = 0; }; class D : B { }; int main() { B b; D* q = static_cast<D*>(&b); return q != nullptr; }
