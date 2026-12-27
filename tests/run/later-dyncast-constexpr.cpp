// expect: not in the reference yet
// [expr.dynamic.cast]/8, [expr.const.core]/2: `dynamic_cast<const void*>(&d)` of a constexpr object is a constant
// expression (its dynamic type is known, the object being usable in constant expressions); the subset does not
// evaluate dynamic_cast in constant expressions (MODEL.md 14 [I]).
struct B { virtual void g() const {} };
struct D : B { };
constexpr D d{};
constexpr const void* v = dynamic_cast<const void*>(&d);
int main() { return v == &d ? 0 : 1; }
