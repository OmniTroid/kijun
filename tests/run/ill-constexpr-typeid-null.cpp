// expect: ill-formed
// [expr.typeid]/3, [expr.const.core]/2: typeid(*p) for the null pointer value throws an exception of a type that would
// match a handler of type std::bad_typeid, so the initializer of the constexpr reference is not a constant expression
// (S50)
#include <typeinfo>
struct B { virtual void g() const {} };
constexpr const B* np = nullptr;
constexpr const std::type_info& r = typeid(*np);
int main() { return 0; }
