// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) obj-lifetime-5-created-over-padding.2.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2026-12-31: clang 21.1.8 exit 1 at -O0 and -O2 (the padding zero); GCC 16.2.0 exit 0 at -O0 (the stack's 0xff
// bytes under s's padding), 1 at -O2. kijun (without the attributes and volatile): erroneous behavior at *p
// (tests/run/eb-operator-new-non-allocating-int-over-padding-automatic.cpp).
#include <new>
struct S { char a; int b; };
__attribute__((noinline)) static void dirty() { volatile unsigned char x[64]; for (int i = 0; i < 64; i++) x[i] = 0xff; }
__attribute__((noinline)) static int f() { S s{1, 2}; int* p = static_cast<int*>(operator new(sizeof(int), &s)); return *p == 1; }
int main() { dirty(); return f(); }
