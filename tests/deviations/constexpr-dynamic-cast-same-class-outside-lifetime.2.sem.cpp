// expect: ill-formed
// [expr.const.core]/2, [expr.dynamic.cast]/7 (S75): after the delete-expression the operand points to no object within its
// lifetime; a dynamic_cast to its own class is undefined, so not part of a core constant expression
struct B { int v; };
constexpr bool f() { B* p = new B{1}; delete p; B* q = dynamic_cast<B*>(p); return q != nullptr; }
static_assert(f());
int main() { return 0; }
