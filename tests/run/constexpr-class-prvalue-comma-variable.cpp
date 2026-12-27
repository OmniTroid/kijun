// expect: exit 2
// [expr.comma]/1, [dcl.constexpr]/6, [dcl.init.general]/15.6.1: a constexpr variable initialized by a comma whose right
// operand is a class prvalue, which initializes the variable itself (S49; before, not in the reference yet)
struct S { int v; };
constexpr S s = (S{1}, S{2});
static_assert(s.v == 2);
int main() { return s.v; }
