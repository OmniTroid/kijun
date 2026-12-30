// expect: ill-formed
// [expr.const.const]/4: the result of the call is an indeterminate value of unsigned char type, which [basic.indet]/2 lets
// the constant evaluation carry, so the initializer is a core constant expression but not a constant expression
constexpr unsigned char h() { unsigned char* p = new unsigned char; unsigned char c = *p; delete p; return c; }
constexpr unsigned char x = h();
int main() { return 0; }
