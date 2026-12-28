// expect: exit 0
// [basic.types.general]/9, [expr.dynamic.cast]/9, [expr.const.core]/2: a constexpr object of a literal class with a virtual
// base class; dynamic_cast from a pointer to the virtual base class subobject to the most derived class, to an
// intermediate class and to cv void, in constant expressions (S50)
struct V { virtual void f() const {} int v = 1; };
struct B : virtual V { int b = 2; };
struct D : B { int d = 3; };
constexpr D d{};
constexpr const V* pv = &d;
static_assert(dynamic_cast<const D*>(pv) == &d);
static_assert(dynamic_cast<const B*>(pv) == &d);
static_assert(dynamic_cast<const void*>(pv) == &d);
int main() { return dynamic_cast<const D*>(pv)->d == 3 ? 0 : 1; }
