// expect: ill-formed
// [class.bit]/1, [expr.const.core]/2: a bit-field width calling a constexpr function that reads a variable not usable in
// constant expressions (S52)
int n = 3;
constexpr int f() { return n; }
struct S { int b : f(); };
int main() { return 0; }
