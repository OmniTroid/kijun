// expect: exit 0
// [conv.ptr]/3, [expr.static.cast]/10: the null pointer value converted to a base class and back is the null pointer
// value, in constant expressions (S46).
struct B { int b; };
struct D : B { int d; };
constexpr D* n = nullptr;
constexpr B* p = n;
constexpr D* q = static_cast<D*>(p);
static_assert(p == nullptr && q == nullptr);
int main() { return 0; }
