// expect: ill-formed
// [expr.const.init]/5, /7: a const parameter is not constant-initialized
int f(const int n) { constexpr int x = n; return x; }
int main() { return f(1); }
