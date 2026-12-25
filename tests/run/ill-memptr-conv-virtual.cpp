// expect: ill-formed
// [conv.mem]/2: B is a virtual base class of D ([class.mi]/4: transitively virtual)
struct B { int x; };
struct D : virtual B { };
int main() { int D::* p = &B::x; return p != 0; }
