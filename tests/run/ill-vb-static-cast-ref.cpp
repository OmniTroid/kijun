// expect: ill-formed
// [expr.static.cast]/2: nor a reference
struct V { int v; };
struct D : virtual V { };
int main() { D d; V& rv = d; D& rd = static_cast<D&>(rv); return &rd == &d; }
