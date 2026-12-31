// Probe of docs/UNCLEAR.md (S81). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) obj-lifetime-5-created-over-padding.1.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2026-12-31: clang 21.1.8 and GCC 16.2.0 exit 1 at -O0 and -O2 (the int's bytes 1 to 3 are s's zero padding),
// the sanitizers reporting nothing. kijun: exit 1 (tests/run/operator-new-non-allocating-int-over-padding.cpp).
#include <new>
struct S { char a; int b; };
S s{1, 2};
int main() { int* p = static_cast<int*>(operator new(sizeof(int), &s)); int r = *p; new (&s) S{1, 2}; return r; }
