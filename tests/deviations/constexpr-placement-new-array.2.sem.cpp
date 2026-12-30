// expect: exit 7
// [expr.const.core]/2 (S66): the same in place of a local array of the evaluation, read through the result and the old name
#include <new>
constexpr int f() { int buf[2] = {1, 2}; int* p = new (buf) int[2]{3, 4}; return p[1] + buf[0]; }
static_assert(f() == 7);
int main() { return f(); }
