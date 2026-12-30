// expect: ill-formed
// [expr.new]/24, [basic.indet]/2, [expr.const.core]/2 (S66): the elements an array placement new-expression without a
// new-initializer creates are default-initialized, their values indeterminate (MODEL.md 9.1's S62 [I]), and reading one is
// undefined
#include <new>
constexpr int f() { int buf[2] = {1, 2}; int* p = new (buf) int[2]; return p[0]; }
static_assert(f() == 1);
int main() { return 0; }
