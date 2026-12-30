// expect: exit 11
// expect rtl: exit 11
// [expr.call]/8 (S66): the size argument, of which the bound is part, and the placement argument of operator new[](std::size_t,
// void*) are indeterminately sequenced: the policy's order (`--order`), as written (`bp`, as Clang and GCC) or reversed (`pb`)
extern "C" int putchar(int);
#include <new>
int buf[2];
void* pl() { putchar('p'); return buf; }
int b() { putchar('b'); return 2; }
int main() { int* p = new (pl()) int[b()]{5, 6}; putchar('\n'); return p[1] + buf[0]; }
