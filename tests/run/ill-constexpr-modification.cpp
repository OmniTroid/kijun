// expect: ill-formed
// [expr.const.core]/2: a modification of an object whose lifetime did not begin within the evaluation
int g;
constexpr int x = (g = 2);
int main() { return x; }
