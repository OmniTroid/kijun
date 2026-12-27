// expect: ill-formed
// [expr.const.init]/5, /7: a const int whose initializer reads a variable is not constant-initialized
int g = 1;
const int k = g;
constexpr int x = k;
int main() { return x; }
