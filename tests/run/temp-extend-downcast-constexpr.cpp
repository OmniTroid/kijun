// expect: exit 0
// [class.temporary]/6's cast bullet, [expr.static.cast]/2, [expr.const.init]: a constexpr reference through a
// static_cast to a reference to a derived class extends the D temporary, and constant evaluation follows the reference
// downcast to it (S46; before, not in the reference yet). The static_assert reading it is
// constexpr-reference-class-temporary's probe 5 (GCC rejects the read).
struct B { int b; };
struct D : B { int d; };
constexpr const D& r = static_cast<const D&>(static_cast<const B&>(D{{1}, 2}));
int main() { return r.d - 2; }
