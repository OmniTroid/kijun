// expect: exit 2
// [dcl.constexpr]/6, [expr.cond]/7: a constexpr variable initialized by a class prvalue conditional (S49)
struct S { int v; unsigned b : 3; };
constexpr bool c = false;
constexpr S s = c ? S{1, 1} : S{2, 10};
constexpr S t = true ? (false ? S{3, 0} : S{4, 4}) : S{5, 5};
static_assert(s.v == 2 && s.b == 2 && t.v == 4);
int main() { return s.v; }
