// expect: ill-formed
// [expr.const.core]/9, [expr.const.const]/5: a reference initialized by a call is not usable in constant
// expressions, so it is treated as binding to an unspecified object, whose address is not a constant expression
int g;
int& h() { return g; }
int& rd = h();
constexpr int* pd = &rd;
int main() { return 0; }
