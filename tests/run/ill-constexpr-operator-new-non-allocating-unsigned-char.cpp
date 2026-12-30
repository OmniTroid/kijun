// expect: ill-formed
// [intro.object]/16, [expr.const.core]/2 (S70): during constant evaluation the call creates no int in the array of unsigned char,
// so the conversion of its result, a pointer to an unsigned char element, to int* is not a core constant expression
#include <new>
struct W { int pad; unsigned char c[4]; };
constexpr int f() { W w{}; int* p = static_cast<int*>(operator new(sizeof(int), w.c)); *p = 3; return *p; }
static_assert(f() == 3);
int main() { return 0; }
