// expect: ill-formed
// [expr.const.core]/2: the construction of an exception object its evaluation does not destroy
constexpr int x = (throw 1, 2);
int main() { return x; }
