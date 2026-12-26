// expect: ill-formed
// [class.bit]/1, [expr.const.core]/2: a bit-field's width is an integral constant expression; a call
// of a static member function that is not constexpr is not one
struct S { static int f() { return 1; } int b : f(); };
int main() { return 0; }
