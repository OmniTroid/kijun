// expect: exit 0
// [expr.dynamic.cast]/8, [expr.const.core]/2: dynamic_cast to a pointer to cv void of a pointer to a base class
// subobject of a constexpr object is a pointer to the most derived object, a constant expression (the object is
// usable in constant expressions, so its dynamic type is known; S50, before not in the reference yet)
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
constexpr D d{};
constexpr const B* pb = &d;
constexpr const C* pc = &d;
static_assert(dynamic_cast<const void*>(pb) == &d);
static_assert(dynamic_cast<const void*>(pc) == static_cast<const void*>(&d));
constexpr const void* v = dynamic_cast<const void*>(pc);
static_assert(v == &d);
constexpr const void* w = dynamic_cast<const void*>(&d);
int main() { return v == &d && w == &d ? 0 : 1; }
