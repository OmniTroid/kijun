// expect: ill-formed
// [expr.const.core]/2, [expr.dynamic.cast]/7, [basic.life]/7 (S75): a dynamic_cast to the operand's own class
// ([expr.dynamic.cast]/3) of a pointer to an object whose lifetime an explicit destructor call ended within the evaluation has
// undefined behavior, so the condition is not a core constant expression
#include <new>
struct B { int v; };
constexpr bool f() { B b{1}; b.~B(); B* q = dynamic_cast<B*>(&b); new (&b) B{2}; return q == &b; }
static_assert(f());
int main() { return 0; }
