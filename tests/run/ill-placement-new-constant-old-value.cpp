// expect: ill-formed
// [basic.life]/2's example in a constant expression: the storage of x is reused before the new-initializer is evaluated, so
// x.m reads an object outside its lifetime, undefined behavior ([expr.const.core]/2)
#include <new>
struct S { int m; };
constexpr int f() { S x{1}; new (&x) S{x.m}; return x.m; }
static_assert(f() == 1);
int main() { return 0; }
