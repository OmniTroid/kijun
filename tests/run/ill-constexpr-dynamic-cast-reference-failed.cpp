// expect: ill-formed
// [expr.dynamic.cast]/10, [expr.const.core]/2: a failed dynamic_cast to a reference type on an object created within the
// evaluation throws an exception of a type that would match a handler of type std::bad_cast
#include <typeinfo>
struct A { constexpr virtual ~A() {} };
struct B : A { };
constexpr bool f() { A a; B& b = dynamic_cast<B&>(a); return &b != nullptr; }
static_assert(f());
int main() { return 0; }
