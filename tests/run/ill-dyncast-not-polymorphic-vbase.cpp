// expect: ill-formed
// [expr.dynamic.cast]/5: a class with a virtual base class but no virtual function is not polymorphic
// ([class.virtual]/1)
struct V { int v; }; struct D : virtual V { };
int main() { D d; V* vp = &d; D* p = dynamic_cast<D*>(vp); return p != nullptr; }
