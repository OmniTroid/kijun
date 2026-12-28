// expect: not in the reference yet
// [dcl.constexpr]/6: constant destruction of a constexpr variable whose destructor is a user-provided constexpr destructor ([basic.types.general]/9: literal)
struct S { int v = 1; constexpr ~S() {} };
constexpr S s;
int main() { return s.v - 1; }
