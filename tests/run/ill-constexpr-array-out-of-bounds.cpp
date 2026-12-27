// expect: ill-formed
// [expr.const.core]/2, [expr.sub]/1, [expr.add]/4: a subscript out of the bounds of a constexpr array
constexpr int a[2] = {1, 2};
constexpr int x = a[2];
int main() { return x; }
