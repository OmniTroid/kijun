// expect: ill-formed
// [expr.static.cast]/11: a static_cast to a pointer to a derived class does not remove const
struct B { int b = 0; }; struct D : B { }; int main() { D d; const B* p = &d; D* q = static_cast<D*>(p); return q->b; }
