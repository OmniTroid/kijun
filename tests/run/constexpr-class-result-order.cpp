// expect: exit 0
// [basic.start.static]/2: a variable with static storage duration initialized by a constexpr constructor whose
// invocation is a constant expression is constant-initialized, before any dynamic initialization: the earlier dynamic
// initialization of `y` reads its value (S55; before, dynamic initialization, and `y` read 0)
struct S { int a; constexpr S(int x) : a(x) {} };
int f();
int y = f();
S s(5);
int f() { return s.a; }
int main() { return y == 5 ? 0 : 1; }
