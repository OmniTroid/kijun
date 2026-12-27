// expect: ill-formed
// [expr.add]/4: `a - 1` points before the first element
int a[3];
constexpr int* p = a - 1;
int main() { return 0; }
