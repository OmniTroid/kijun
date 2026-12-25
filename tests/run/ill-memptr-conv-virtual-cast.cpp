// expect: ill-formed
// [expr.static.cast]/11, [expr.cast]/4: the cast notation converts a pointer to member to one of an
// unambiguous non-virtual base class only; the conversion back from the virtual base class V is not
// valid ([conv.mem]/2)
struct V { int x; };
struct D : virtual V { int y; };
int main() { int V::* p = (int V::*)&D::y; return p != 0; }
