// expect: undefined
// [class.temporary]/6: `*static_cast<const D*>(&x)` is not one of the forms (`*` and `&`), so the D temporary is
// destroyed at the end of the full-expression and the reference dangles (`TExpr.downcast`, not `downcastRef`)
struct B { int b; };
struct D : B { int d; };
int main() { const D& r = *static_cast<const D*>(&static_cast<const B&>(D{{1}, 2})); return r.d; }
