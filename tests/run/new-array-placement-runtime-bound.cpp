// expect: exit 9
// [expr.new]/8, /9, /24 (S66): an array placement new-expression with a bound evaluated at run time: the first element by the
// braced-init-list, the second copy-initialized from an empty initializer list
#include <new>
int n = 2;
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[n]{3}; return p[0] + p[1] + 2 * buf[0]; }
