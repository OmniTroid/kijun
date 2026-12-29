// expect: ill-formed
// [expr.const.core]/2, [expr.mul]/4: an operation with undefined behavior, division by zero, in an enumerator (S52)
constexpr int d(int x) { return 10 / x; }
enum E { e = d(0) };
int main() { return 0; }
