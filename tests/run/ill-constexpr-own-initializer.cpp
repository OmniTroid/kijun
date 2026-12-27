// expect: ill-formed
// [expr.const.init]/7: a variable is not usable in constant expressions in its own initializer
constexpr int x = x + 1;
int main() { return x; }
