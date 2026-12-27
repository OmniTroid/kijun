// expect: ill-formed
// [expr.add]/4: the element `&a[0][0] + 4` is not in the array object `a[0]` of three elements
int a[2][3];
constexpr int* p = &a[0][0] + 4;
int main() { return 0; }
