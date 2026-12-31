// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) class-copy-assign-12-padding.1.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2026-12-31: clang 21.1.8 exit 0 at -O0 and -O2; GCC 16.2.0 exit 1 at -O0 (d's padding after d = a holds a's
// stack bytes, 0xab: the trivial assignment copies the bytes), 0 at -O2. kijun (without the attributes and volatile): exit 0 (the
// memberwise copy leaves d's padding zero).
#include <new>
struct S { char a; int b; };
S d{1, 2};
__attribute__((noinline)) static void dirty() { volatile unsigned char x[64]; for (int i = 0; i < 64; i++) x[i] = 0xab; }
__attribute__((noinline)) static void f() { S a{1, 2}; d = a; }
int main() { dirty(); f(); int* p = static_cast<int*>(operator new(sizeof(int), &d)); int r = *p; new (&d) S{1, 2}; return r == 1 ? 0 : r & 255; }
