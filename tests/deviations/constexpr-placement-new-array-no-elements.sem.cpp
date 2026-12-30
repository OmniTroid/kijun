// expect: ill-formed
// [expr.const.core]/2, [basic.life]/9 (S66, docs/UNCLEAR.md): no object is transparently replaceable by an array of no elements
// (none is of its type with storage it exactly overlays), so the placement argument of `new (buf) int[0]` does not point to the
// first element of such an object
#include <new>
constexpr int f() { int buf[2] = {1, 2}; int* p = new (buf) int[0]; return (p == buf) + 2 * buf[1]; }
static_assert(f() == 5);
int main() { return f(); }
