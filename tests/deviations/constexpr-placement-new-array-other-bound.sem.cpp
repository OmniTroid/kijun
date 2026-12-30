// expect: ill-formed
// [expr.const.core]/2, [basic.life]/9 (S66): an array of three int is not transparently replaceable by an array of two (not
// of the same type), so the placement argument does not point to the first element of an object transparently replaceable
// by the array object the new-expression creates
#include <new>
constexpr int f() { int buf[3] = {1, 2, 3}; int* p = new (buf) int[2]{3, 4}; return p[1]; }
static_assert(f() == 4);
int main() { return 0; }
