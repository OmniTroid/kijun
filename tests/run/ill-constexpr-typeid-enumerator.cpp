// expect: ill-formed
// [dcl.enum]/5, [expr.const.core]/2, [expr.typeid]/3: an enumerator value whose evaluation throws std::bad_typeid is not a
// constant expression (S50)
#include <typeinfo>
struct B { virtual void g() const {} };
constexpr const B* np = nullptr;
enum E { a = typeid(*np) == typeid(B) };
int main() { return 0; }
