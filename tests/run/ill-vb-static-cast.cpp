// expect: ill-formed
// [expr.static.cast]/10: a pointer to a virtual base class is not cast to a pointer to a class
// derived from it
struct V { int v; };
struct D : virtual V { };
int main() { D d; V* pv = &d; D* pd = static_cast<D*>(pv); return pd == &d; }
