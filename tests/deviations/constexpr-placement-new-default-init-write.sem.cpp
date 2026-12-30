// expect: exit 2
// [basic.life]/2 (S62): the int a placement new-expression without a new-initializer creates is within its lifetime once its
// (vacuous) initialization is complete, so assigning it and reading it back is a core constant expression
#include <new>
constexpr int f() { int i = 1; new (&i) int; i = 2; return i; }
static_assert(f() == 2);
int main() { return f(); }
