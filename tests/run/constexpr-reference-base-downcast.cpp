// expect: exit 0
// [expr.static.cast]/2, [expr.const.init]/6: a constexpr reference to the base class subobject of a constexpr object,
// cast back to the derived class in constant expressions: the member read and the address (S46).
struct B { int b; };
struct D : B { int d; };
constexpr D dd{{1}, 2};
constexpr const B& rb = dd;
static_assert(static_cast<const D&>(rb).d == 2);
static_assert(&static_cast<const D&>(rb) == &dd);
int main() { return static_cast<const D&>(rb).d - 2; }
