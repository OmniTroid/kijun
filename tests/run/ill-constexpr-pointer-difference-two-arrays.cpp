// expect: ill-formed
// [expr.add]/5: subtracting pointers into two different array objects has undefined behavior
int a[3];
int b[3];
constexpr long d = a - b;
int main() { return 0; }
