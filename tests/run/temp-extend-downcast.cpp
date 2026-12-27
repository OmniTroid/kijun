// expect: exit 0
// [class.temporary]/6, [expr.static.cast]/2: a static_cast to a reference to a derived class of a temporary expression
// refers to its complete object, which the reference extends (S44, TExpr.downcastRef; before, a stop: its typed tree was
// that of `*static_cast<const D*>(&x)`, which extends nothing)
struct B { int b; };
struct D : B { int d; };
int main() { const D& r = static_cast<const D&>(static_cast<const B&>(D{{1}, 2})); return r.d - 2; }
