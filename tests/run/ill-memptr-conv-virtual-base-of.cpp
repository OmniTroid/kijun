// expect: ill-formed
// [conv.mem]/2, [class.mi]/4: B is a base class of the virtual base class V of D, so a transitively
// virtual base class of D
struct B { int x; };
struct V : B { };
struct D : virtual V { };
int main() { int D::* p = &B::x; return p != 0; }
