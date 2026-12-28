// expect: exit 0
// [expr.dynamic.cast]/6, /10: the null pointer value gives the null pointer value, and a failed run-time check of a cast
// to a pointer type the null pointer value, in constant expressions (S50)
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
struct E : B { };
constexpr E e{};
constexpr const B* pe = &e;
constexpr const B* np = nullptr;
static_assert(dynamic_cast<const D*>(pe) == nullptr);
static_assert(dynamic_cast<const C*>(pe) == nullptr);
static_assert(dynamic_cast<const E*>(pe) == &e);
static_assert(dynamic_cast<const D*>(np) == nullptr);
static_assert(dynamic_cast<const void*>(np) == nullptr);
static_assert(!dynamic_cast<const D*>(pe));
constexpr const D* q = dynamic_cast<const D*>(pe);
int main() { return q == nullptr ? 0 : 1; }
