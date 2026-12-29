// expect: exit 1
// [dcl.constexpr]/2, /6, [basic.types.general]/9: a constexpr variable initialized by a user-provided constexpr
// constructor, constant-initialized: its value the constant evaluation of the constructor's invocation gives (S55;
// before, the constant mode stopped at the class result, S52 to S54)
struct S { int a; constexpr S(int x) : a(x) {} };
constexpr S s(1);
static_assert(s.a == 1);
int main() { return s.a; }
