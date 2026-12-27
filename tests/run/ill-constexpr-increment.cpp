// expect: ill-formed
// [expr.const.core]/2: a modification by an increment
int g;
constexpr int x = g++;
int main() { return x; }
