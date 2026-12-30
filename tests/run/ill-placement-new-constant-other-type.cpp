// expect: ill-formed
// [expr.const.core]/2: an int object is not transparently replaceable by a float object ([basic.life]/9: of the same type)
#include <new>
constexpr int f() { int i = 1; new (&i) float(2); return 1; }
static_assert(f() == 1);
int main() { return 0; }
