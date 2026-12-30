// expect: ill-formed
// [intro.object]/16, [expr.const.core]/2 (S70): during constant evaluation the call creates nothing, so its result points to x, an int,
// and the conversion from void* to float* is not a core constant expression
#include <new>
constexpr int f() { int x = 1; float* p = static_cast<float*>(operator new(sizeof(float), &x)); *p = 2.0f; return 1; }
static_assert(f() == 1);
int main() { return 0; }
