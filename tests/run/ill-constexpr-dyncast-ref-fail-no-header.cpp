// expect: ill-formed
// [expr.dynamic.cast]/10, [expr.const.core]/2: a failed dynamic_cast to a reference type "that would throw an exception
// where no definition of the exception type is reachable" (std::bad_cast, <typeinfo> not included) is not a core
// constant expression (S50)
struct B { virtual void g() const {} };
struct D : B { };
struct E : B { };
constexpr E e{};
static_assert(&dynamic_cast<const D&>(static_cast<const B&>(e)) != nullptr);
int main() { return 0; }
