// expect: ill-formed
// [expr.const.core]/2, [basic.life]/8 (S61): a read of an object whose lifetime a pseudo-destructor call ended is undefined, so
// not a constant expression
using I = int;
constexpr int f() { int i = 1; i.~I(); return i; }
static_assert(f() == 1);
int main() { return 0; }
