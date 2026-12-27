// expect: not in the reference yet
// [expr.comma]/1, [dcl.constexpr]/6: a constexpr variable initialized by a comma whose right operand is a class prvalue
struct S { int v; };
constexpr S s = (S{1}, S{2});
static_assert(s.v == 2);
int main() { return s.v; }
