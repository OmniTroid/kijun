// expect: exit 1
// [dcl.constexpr]/6, [expr.const.defns]/3: constant destruction of a constexpr variable whose destructor is a
// user-provided constexpr destructor: the hypothetical expression destroying it, its lifetime considered to start within
// it, is a core constant expression (its destructor modifies only the object itself) (S55; before, a stop)
struct S { int v = 1; constexpr ~S() { v = 0; } };
constexpr S s;
static_assert(s.v == 1);
int main() { return s.v; }
