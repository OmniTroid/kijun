// expect: ill-formed
// [expr.const.core]/2: the default member initializer of an aggregate invokes a non-constexpr function
int f() { return 1; }
struct S { int a = f(); };
constexpr S s{};
int main() { return s.a; }
