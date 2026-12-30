// expect: undefined
// [expr.new]/24, [basic.indet]/2 (S66; MODEL.md 9.1's S62 [I]): the elements an array placement new-expression without a
// new-initializer creates are default-initialized, their values indeterminate, and reading one is undefined
#include <new>
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[2]; return p[1]; }
