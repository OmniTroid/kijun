// expect: ill-formed
// [expr.static.cast]/11: the cv-qualification of the result is at least that of the operand
struct B { int x; };
struct D : B { int y; };
int main() { const int D::* p = &D::y; int B::* q = static_cast<int B::*>(p); return q != 0; }
