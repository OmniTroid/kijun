// expect: exit 0
// [expr.dynamic.cast]/8, [expr.const.core]/2: `dynamic_cast<const void*>(&d)` of a constexpr object is a constant
// expression, its dynamic type known (the object being usable in constant expressions): a pointer to the most derived
// object (S50; before, not in the reference yet, `later-dyncast-constexpr.cpp`)
struct B { virtual void g() const {} };
struct D : B { };
constexpr D d{};
constexpr const void* v = dynamic_cast<const void*>(&d);
int main() { return v == &d ? 0 : 1; }
