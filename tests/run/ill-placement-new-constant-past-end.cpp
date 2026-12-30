// expect: ill-formed
// [expr.const.core]/2: a pointer past the end of an array points to no object, so to none transparently replaceable
#include <new>
constexpr int f() { int a[2] = {1, 2}; new (&a[2]) int(4); return 1; }
static_assert(f() == 1);
int main() { return 0; }
