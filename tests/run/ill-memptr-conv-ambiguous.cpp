// expect: ill-formed
// [conv.mem]/2: B is an ambiguous base class of D (D : L, R with both derived from B)
struct B { int x; };
struct L : B { };
struct R : B { };
struct D : L, R { };
int main() { int D::* p = &B::x; return p != 0; }
