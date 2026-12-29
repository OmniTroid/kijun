// expect: ill-formed
// [expr.const.const]/4, [intro.object]/12, [dcl.constexpr]/6: the constructor leaves a member uninitialized, so the
// result object has a constituent value that is erroneous and the initializer is not a constant expression
struct S { int a, b; constexpr S(int x) : a(x) {} };
constexpr S s(1);
int main() { return 0; }
