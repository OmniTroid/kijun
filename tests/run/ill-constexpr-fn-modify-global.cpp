// expect: ill-formed
// [expr.const.core]/2: a modification of an object whose lifetime did not begin within the evaluation, in an enumerator
// (S52)
int n = 1;
constexpr int g() { n = 2; return 1; }
enum E { e = g() };
int main() { return 0; }
