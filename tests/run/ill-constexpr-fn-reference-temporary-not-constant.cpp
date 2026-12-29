// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2, [expr.mul]/4: the temporary's initializer, a call of a constexpr function,
// divides by zero, so the constexpr reference is not constant-initializable
constexpr int f(int x) { return 10 / x; }
constexpr const int& r = f(0);
int main() { return 0; }
