// expect: exit 0
// expect rtl: exit 0
// [expr.call]/8 (S67): the initializations of the parameters of operator new(std::size_t, std::align_val_t) and of operator
// delete(void*, std::align_val_t) are indeterminately sequenced, in the policy's order (Clang evaluates left to right, GCC
// right to left)
#include <new>
extern "C" int putchar(int);
unsigned long sz() { putchar('s'); return 16; }
std::align_val_t al() { putchar('a'); return std::align_val_t(32); }
void* id(void* p) { putchar('p'); return p; }
int main() { void* p = operator new(sz(), al()); operator delete(id(p), al()); return 0; }
