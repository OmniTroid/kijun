// expect: exit 4
// [dcl.constexpr]/6, [dcl.init.general]/9: value-initialization of an aggregate with a default member initializer,
// by S() and S{}, is a constant expression
struct S { int a; int b = 2; };
constexpr S s = S();
constexpr S t = S{};
int main() { return s.b + t.b + s.a + t.a; }
