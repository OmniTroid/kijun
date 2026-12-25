// expect: undefined: a pointer to member cast to a base class that neither contains its member nor is a base class of the class containing it, per subobject [expr.static.cast]/11
// [expr.static.cast]/11: `int D::*` from `&L::a` cast to `int R::*` for `D : L, R`: R neither
// contains L::a nor is a base class of L
struct L { int a; };
struct R { int r; };
struct D : L, R { int d; };
int main() { int D::* p = &L::a; int R::* q = static_cast<int R::*>(p); return q != 0; }
