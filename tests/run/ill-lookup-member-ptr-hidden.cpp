// expect: ill-formed
// [class.qual]/1, [expr.unary.op]/3: `&D::m` names D::m, which hides B::m, so it has type
// `int D::*`, which does not convert to `int B::*` ([conv.mem]/2 converts the other way)
struct B { int m; };
struct D : B { int m; };
int main() { int B::* p = &D::m; return 0; }
