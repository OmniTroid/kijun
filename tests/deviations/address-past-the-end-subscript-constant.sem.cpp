// expect: ill-formed
// [expr.sub]/2, [expr.unary.op]/1: `a[3]` is `*(a + 3)`, an indirection through a pointer past the end of the array,
// which points to no object: undefined behavior, so `&a[3]` is not a constant expression ([expr.const.core]/2).
// Clang and GCC accept it as the pointer past the end (catalogue entry address-past-the-end-subscript-constant).
int a[3];
constexpr int* p = &a[3];
int main() { return 0; }
