// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2: the lvalue-to-rvalue conversion of a variable that is not usable in constant expressions ([expr.const.init]/7)
int g = 2;
constexpr int x = g;
int main() { return x; }
