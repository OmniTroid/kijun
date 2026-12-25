// expect: ill-formed
// [conv.mem]/2: the target class is a complete class derived from B; D is only declared here
struct B { int x; };
struct D;
int D::* p = &B::x;
struct D : B { };
int main() { return p != 0; }
