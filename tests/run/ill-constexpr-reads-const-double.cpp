// expect: ill-formed
// [expr.const.init]/6: a const double is not potentially-constant, so not usable in constant expressions
const double g = 2;
constexpr double x = g;
int main() { return (int)x; }
