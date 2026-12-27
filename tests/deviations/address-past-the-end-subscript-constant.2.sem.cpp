// expect: ill-formed
// [expr.unary.op]/1: `&*(a + 3)`, the indirection through the pointer past the end of a constexpr array
constexpr int a[3] = {1, 2, 3};
constexpr const int* p = &*(a + 3);
int main() { return 0; }
