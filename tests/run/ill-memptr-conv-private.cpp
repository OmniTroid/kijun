// expect: ill-formed
// [conv.mem]/2: B is an inaccessible base class of D ([class.access.base]/4) where the conversion is
// necessitated
struct B { int x; };
struct D : private B { };
int main() { int D::* p = &B::x; return p != 0; }
