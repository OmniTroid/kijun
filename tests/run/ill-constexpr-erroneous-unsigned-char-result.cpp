// expect: ill-formed
// [expr.const.const]/4: the result is an erroneous value of unsigned char type
constexpr unsigned char h() { unsigned char c; return c; }
constexpr unsigned char x = h();
int main() { return 0; }
