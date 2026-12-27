// expect: exit 0
// [class.temporary]/6's cast bullet, [expr.static.cast]/2, [expr.const.init]/8: a constexpr reference through a
// static_cast to a reference to a derived class extends the D temporary, of a const-qualified type, whose members are
// read in constant expressions (S46)
struct B { int b; };
struct D : B { int d; };
constexpr const D& r = static_cast<const D&>(static_cast<const B&>(D{{1}, 2}));
static_assert(r.d == 2 && r.b == 1);
int main() { return r.d - 2; }
