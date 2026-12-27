// expect: ill-formed
// [expr.cast]/4, [expr.static.cast]/12: the static_cast of a static_cast followed by a const_cast from a virtual base class is ill-formed, and is the interpretation used ("even if a cast resulting from that interpretation is ill-formed")
struct B { int x; };
struct D : virtual B {};
int main() { const B* pb = nullptr; D* q = (D*)pb; (void)q; }
