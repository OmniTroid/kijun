// expect: ill-formed
// [expr.cast]/4: a cast in C-style notation converts to a derived class only from a non-virtual base
// class; V is a base class of a virtual base class, a transitively virtual base class ([class.mi]/4)
struct V { int v; };
struct B : V { };
struct D : virtual B { };
int main() { D d; V* pv = &d; D* pd = (D*)pv; return pd == &d; }
