// expect: not in the reference yet
// [class.temporary]/6, [expr.static.cast]/2, [expr.const.init]: a constexpr reference through a static_cast to a
// reference to a derived class (constant evaluation of the reference downcast)
struct B { int b; };
struct D : B { int d; };
constexpr const D& r = static_cast<const D&>(static_cast<const B&>(D{{1}, 2}));
int main() { return r.d - 2; }
