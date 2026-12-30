// expect: ill-formed
// [expr.const.core]/2, [expr.delete]/3 (S63): the static type B is not similar to the dynamic type D and has no virtual
// destructor, so the delete-expression has undefined behavior
struct B { int b; };
struct D : B { int d; };
constexpr int f() { B* p = new D; delete p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
