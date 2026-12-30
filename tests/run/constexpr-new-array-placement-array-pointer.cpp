// expect: exit 7
// [expr.const.core]/2, [basic.life]/9 (S66): an array placement new-expression whose placement argument points to a local array
// object of the evaluation that the new array object transparently replaces (the bullet's first alternative) is a core constant
// expression; the old array's name designates the new one
#include <new>
constexpr int f() { int buf[2] = {1, 2}; int* p = new (&buf) int[2]{3, 4}; return p[1] + buf[0]; }
static_assert(f() == 7);
int main() { return f(); }
