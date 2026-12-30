// expect: ill-formed
// [basic.indet]/1, /2 (MODEL.md 9.1 [I]): the int a placement new-expression without a new-initializer creates has an
// indeterminate value, whose read is undefined, so not a core constant expression
#include <new>
constexpr int f() { int i = 1; new (&i) int; return i; }
static_assert(f() == 1);
int main() { return 0; }
