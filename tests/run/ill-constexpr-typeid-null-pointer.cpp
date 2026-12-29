// expect: ill-formed
// [expr.typeid]/3, [expr.const.core]/2: typeid of `*p` for a null pointer `p` created within the evaluation throws an
// exception of a type that would match a handler of type std::bad_typeid, which the evaluation does not destroy
#include <typeinfo>
struct A { constexpr virtual ~A() {} };
constexpr bool f() { A* p = nullptr; return typeid(*p) == typeid(A); }
static_assert(f());
int main() { return 0; }
