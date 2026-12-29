// expect: exit 7
// [class.bit]/1, [expr.const.core]/2: a bit-field width calling a constexpr function: 3 bits, so 15 is stored as 7
// ([class.bit]/4) (S52)
constexpr int f() { return 3; }
struct S { unsigned b : f(); };
int main() { S s{}; s.b = 15; return s.b; }
