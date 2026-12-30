// expect: ill-formed
// [expr.const.core]/2, [basic.life]/9, /12 (S62): a const complete object is not transparently replaceable, and creating an
// object within its storage is undefined, so the placement new-expression is not a core constant expression
#include <new>
constexpr int f() { const int c = 1; new (const_cast<int*>(&c)) int(4); return 1; }
static_assert(f() == 1);
int main() { return 0; }
